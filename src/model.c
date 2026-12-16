#include <assert.h>

#include "simple_logger.h"

#include "gfc_config.h"
#include "gfc_pak.h"

#include "gf2d_actor.h"

#include "gf3d_buffers.h"
#include "gf3d_swapchain.h"
#include "gf3d_commands.h"
#include "gf3d_vgraphics.h"
#include "gf3d_obj_load.h"
#include "gf3d_uniform_buffers.h"
#include "gf3d_lights.h"
#include "gf3d_materials.h"
#include "gf3d_camera.h"
#include "gf3d_gltf_parse.h"

#include "model.h"

extern int __DEBUG;

typedef struct
{
    Uint8                   initialized;
    Model* model_list;
    Uint32                  max_models;
    Uint32                  chain_length;   /**<length of swap chain*/
    VkDevice                device;
    Pipeline* pipe;           /**<the pipeline associated with model rendering*/
    Texture* defaultTexture; /**<if a model has no texture, use this one*/
    Texture* defaultNormal;  /**<if a model has no normal map, use this one*/
}ModelManager;

static ModelManager model_manager = { 0 };

void model_delete(Model* model);
Model* model_get_by_filename(const char* filename);

MeshUBO model_get_highlight_ubo(
    GFC_Matrix4 modelMat,
    GFC_Color highlightGFC_Color);

void model_manager_close()
{
    int i;
    for (i = 0; i < model_manager.max_models; i++)
    {
        model_delete(&model_manager.model_list[i]);
    }
    if (model_manager.model_list)
    {
        free(model_manager.model_list);
    }
    memset(&model_manager, 0, sizeof(ModelManager));
    if (__DEBUG)slog("model manager closed");
}

void model_manager_init(Uint32 max_models)
{
    if (max_models == 0)
    {
        slog("cannot intilizat model manager for 0 models");
        return;
    }
    model_manager.chain_length = gf3d_swapchain_get_chain_length();
    model_manager.model_list = (Model*)gfc_allocate_array(sizeof(Model), max_models);
    model_manager.max_models = max_models;
    model_manager.device = gf3d_vgraphics_get_default_logical_device();
    model_manager.pipe = gf3d_mesh_get_pipeline();
    model_manager.defaultTexture = gf3d_texture_load("images/default.png");
    model_manager.defaultNormal = gf3d_texture_load("images/defaultNormalMap.png");
    model_manager.initialized = 1;
    if (__DEBUG)slog("model manager initialized");
    atexit(model_manager_close);
}

Model* model_get_by_filename(const char* filename)
{
    int i;
    if (!model_manager.initialized)return NULL;
    for (i = 0; i < model_manager.max_models; i++)
    {
        if (!model_manager.model_list[i].refCount)
        {
            continue;
        }
        if (strcmp(filename, model_manager.model_list[i].filename) == 0)return &model_manager.model_list[i];
    }
    return NULL;
}

Model* model_new()
{
    int i;
    if (!model_manager.initialized)return NULL;
    //first pass for unused spots
    for (i = 0; i < model_manager.max_models; i++)
    {
        if (!strlen(model_manager.model_list[i].filename))
        {
            model_delete(&model_manager.model_list[i]);
            model_manager.model_list[i].refCount = 1;
            gfc_matrix4_identity(model_manager.model_list[i].matrix);
            model_manager.model_list[i].mesh_list = gfc_list_new();
            return &model_manager.model_list[i];
        }
    }
    //second pass to reuse slots no longer active
    for (i = 0; i < model_manager.max_models; i++)
    {
        if (!model_manager.model_list[i].refCount)
        {
            model_delete(&model_manager.model_list[i]);
            model_manager.model_list[i].refCount = 1;
            gfc_matrix4_identity(model_manager.model_list[i].matrix);
            model_manager.model_list[i].mesh_list = gfc_list_new();
            return &model_manager.model_list[i];
        }
    }
    slog("unable to make a new model, out of space");
    return NULL;
}

void model_move(Model* in, GFC_Vector3D offset, GFC_Vector3D rotation)
{
    int i, c;
    Mesh* mesh;
    if (!in);
    c = gfc_list_get_count(in->mesh_list);
    for (i = 0; i < c; i++)
    {
        mesh = gfc_list_get_nth(in->mesh_list, i);
        if (!mesh)continue;
        gf3d_mesh_move_vertices(mesh, offset, rotation);
    }
}

void model_append(Model* modelA, Model* modelB, GFC_Vector3D offsetB, GFC_Vector3D rotation)
{
    int i, c;
    Mesh* meshA, * meshB;
    if ((!modelA) || (!modelB))return;
    //only merge up to the minimum number of meshes between the two
    c = MIN(gfc_list_get_count(modelA->mesh_list), gfc_list_get_count(modelB->mesh_list));
    for (i = 0; i < c; i++)
    {
        meshA = gfc_list_get_nth(modelA->mesh_list, i);
        meshB = gfc_list_get_nth(modelB->mesh_list, i);
        if ((!meshA) || (!meshB))continue;
        gf3d_mesh_append(meshA, meshB, offsetB, rotation);
    }
}


Model* model_copy(Model* in)
{
    int i, c;
    Mesh* mesh;
    Mesh* meshNew;
    Model* out;
    if (!in)
    {
        slog("no input to copy");
        return NULL;
    }
    out = model_new();
    if (!out)
    {
        slog("failed to get a copy model");
        return NULL;
    }

    gfc_line_sprintf(out->filename, "%s.dup", in->filename);

    if (in->mesh_list)
    {
        out->mesh_list = gfc_list_new();
        c = gfc_list_get_count(in->mesh_list);
        for (i = 0; i < c; i++)
        {
            mesh = gfc_list_get_nth(in->mesh_list, i);
            if (!mesh)continue;
            meshNew = gf3d_mesh_copy(mesh);
            if (!meshNew)continue;
            gfc_list_append(out->mesh_list, meshNew);
        }
    }
    out->mesh_as_frame = in->mesh_as_frame;
    if (in->material)
    {
        out->material = in->material;       //if set, use this material when sending draw calls
        out->material->_refCount++;
    }

    if (in->texture)
    {
        out->texture = in->texture;       //if set, use this material when sending draw calls
        out->texture->_refcount++;
    }
    if ((in->textures) && (in->textureCount > 0))
    {
        out->textureCount = in->textureCount;
        out->textures = gfc_allocate_array(sizeof(Texture*), in->textureCount);
        for (i = 0; i < in->textureCount; i++)
        {
            out->textures[i] = in->textures[i];
            if (out->textures[i]) out->textures[i]->_refcount++;
        }
    }
    if (in->normalMap)
    {
        out->normalMap = in->normalMap;       //if set, use this material when sending draw calls
        out->normalMap->_refcount++;
    }
    if (in->armature)
    {
        out->armature = in->armature;       //if set, use this material when sending draw calls
        out->armature->refCount++;
    }
    gfc_matrix4_copy(out->matrix, in->matrix);
    memcpy(&out->bounds, &in->bounds, sizeof(GFC_Box));

    if (in->action_list)
    {
        out->action_list = in->action_list;
        out->action_list->_refCount++;
    }
    return out;
}


Model* model_load(const char* filename)
{
    SJson* json, * config;
    Model* model;
    if (!model_manager.initialized)return NULL;
    if (!filename)return NULL;

    model = model_get_by_filename(filename);
    if (model)
    {
        model->refCount++;
        return model;
    }
    json = gfc_pak_load_json(filename);
    if (!json)return NULL;

    config = sj_object_get_value(json, "model");
    if (!config)
    {
        slog("file %s contains no model object", filename);
        sj_free(json);
        return NULL;
    }
    model = model_load_from_config(config, filename);
    sj_free(json);
    return model;
}

Model* model_load_from_config(SJson* json, const char* filename)
{
    int i, c;
    Mesh* mesh;
    SJson* array, * item, * textures;
    Model* model;
    const char* modelFile;
    const char* textureFile;
    const char* armatureFile;
    const char* animFile;
    const char* materialFile;
    if (!model_manager.initialized)return NULL;
    if (!json)return NULL;

    modelFile = sj_get_string_value(sj_object_get_value(json, "gltf"));
    if (modelFile)
    {
        model = gf3d_gltf_parse_model(modelFile);
        if (!model)return NULL;
    }
    else
    {
        model = model_new();
        if (!model)return NULL;

        if (sj_object_get_value(json, "obj_list"))
        {
            array = sj_object_get_value(json, "obj_list");
            if (!array)
            {
                slog("model file %s obj_list missing objects");
                model_free(model);
                return NULL;
            }
            model->mesh_as_frame = 1;
            c = sj_array_get_count(array);
            for (i = 0; i < c; i++)
            {
                item = sj_array_get_nth(array, i);
                if (!item)continue;
                modelFile = sj_get_string_value(item);
                if (modelFile)
                {
                    mesh = gf3d_mesh_load_obj(modelFile);
                    if (mesh)
                    {
                        gfc_box_cpy(model->bounds, mesh->bounds);
                        gfc_list_append(model->mesh_list, mesh);
                    }
                }
            }
        }
        else if (sj_get_string_value(sj_object_get_value(json, "obj")))
        {
            modelFile = sj_get_string_value(sj_object_get_value(json, "obj"));
            if (!modelFile)
            {
                slog("model file %s obj missing filename");
                model_free(model);
                return NULL;
            }
            mesh = gf3d_mesh_load_obj(modelFile);
            if (!mesh)
            {
                slog("failed to parse mesh data from obj file %s", modelFile);
                model_free(model);
                return NULL;
            }
            gfc_box_cpy(model->bounds, mesh->bounds);
            gfc_list_append(model->mesh_list, mesh);
        }
        else
        {
            //Dummy model, leave it alone for now
            if (__DEBUG)slog("no known way to parse model file");
        }
    }

    armatureFile = sj_get_string_value(sj_object_get_value(json, "armature"));
    if (armatureFile)
    {
        model->armature = gf3d_armature_load(armatureFile);
    }

    if (filename)gfc_line_cpy(model->filename, filename);

    item = sj_object_get_value(json, "matrix");
    if (item)
    {
        sj_value_as_matrix4_vectors(item, model->matrix);
    }

    animFile = sj_object_get_value_as_string(json, "actionListFile");
    if (animFile)
    {
        model->action_list = gfc_action_list_load(animFile);
    }
    else
    {
        item = sj_object_get_value(json, "actionList");
        if (item)
        {
            model->action_list = gfc_action_list_parse(item);
        }
    }

    materialFile = sj_object_get_value_as_string(json, "materialFile");
    if (materialFile)
    {
        model->material = gf3d_material_load(materialFile);
    }
    else
    {
        item = sj_object_get_value(json, "material");
        if (item)
        {
            model->material = gf3d_material_parse_js(item, filename);
        }
    }

    textures = sj_object_get_value(json, "textures");
    if (textures)
    {
        c = sj_array_get_count(textures);
        if (c > 0)
        {
            model->textureCount = c;
            model->textures = gfc_allocate_array(sizeof(Texture*), c);
            for (i = 0; i < c; i++)
            {
                textureFile = sj_get_string_value(sj_array_get_nth(textures, i));
                if (textureFile)
                {
                    model->textures[i] = gf3d_texture_load(textureFile);
                }
                if (!model->textures[i])
                {
                    model->textures[i] = model_manager.defaultTexture;
                    model_manager.defaultTexture->_refcount++;
                }
            }
            model->texture = model->textures[0];
            model->texture->_refcount++;
        }
    }

    textureFile = sj_get_string_value(sj_object_get_value(json, "normalMap"));
    if (textureFile)
    {
        model->normalMap = gf3d_texture_load(textureFile);
    }

    textureFile = sj_get_string_value(sj_object_get_value(json, "texture"));
    if (textureFile)
    {
        if (model->texture) gf3d_texture_free(model->texture);
        model->texture = gf3d_texture_load(textureFile);
    }
    return model;
}


void model_free(Model* model)
{
    if (!model)return;
    if (!model_manager.initialized)return;
    model->refCount--;
}

void model_delete(Model* model)
{
    int i, c;
    Mesh* mesh;
    if (!model_manager.initialized)return;
    if (!model)return;
    c = gfc_list_get_count(model->mesh_list);
    for (i = 0; i < c; i++)
    {
        mesh = gfc_list_get_nth(model->mesh_list, i);
        if (!mesh)continue;
        gf3d_mesh_free(mesh);
    }
    gf3d_material_free(model->material);
    gfc_action_list_free(model->action_list);
    gfc_list_delete(model->mesh_list);
    if (model->textures)
    {
        for (i = 0; i < model->textureCount; i++)
        {
            gf3d_texture_free(model->textures[i]);
        }
        free(model->textures);
    }
    gf3d_texture_free(model->texture);
    gf3d_armature_free(model->armature);
    memset(model, 0, sizeof(Model));
}

Model* model_load_full(const char* modelFile, const char* textureFile)
{
    Mesh* mesh;
    Model* model;
    if (!model_manager.initialized)return NULL;

    model = model_get_by_filename(modelFile);
    if (model)
    {
        model->refCount++;
        return model;
    }
    model = model_new();
    if (!model)return NULL;

    gfc_line_cpy(model->filename, modelFile);

    mesh = gf3d_mesh_load_obj(modelFile);
    if (!mesh)
    {
        model_free(model);
        return NULL;
    }
    gfc_box_cpy(model->bounds, mesh->bounds);
    gfc_list_append(model->mesh_list, mesh);

    model->texture = gf3d_texture_load(textureFile);

    if (!model->texture)
    {
        model->texture = gf3d_texture_load("images/default.png");
    }

    return model;
}

void model_mat_set_scale(ModelMat* mat, GFC_Vector3D scale)
{
    if (!mat)return;
    gfc_vector3d_copy(mat->scale, scale);
}

void model_mat_set_position(ModelMat* mat, GFC_Vector3D position)
{
    if (!mat)return;
    gfc_vector3d_copy(mat->position, position);
}

void model_mat_set_rotation(ModelMat* mat, GFC_Vector3D rotation)
{
    if (!mat)return;
    gfc_vector3d_copy(mat->rotation, rotation);
}

void model_mat_scale(ModelMat* mat, GFC_Vector3D scale)
{
    if (!mat)return;
    gfc_vector3d_multiply(mat->scale, scale);
}

void model_mat_move(ModelMat* mat, GFC_Vector3D translation)
{
    if (!mat)return;
    gfc_vector3d_add(mat->position, mat->position, translation);
}

void model_mat_rotate(ModelMat* mat, GFC_Vector3D rotation)
{
    if (!mat)return;
    gfc_vector3d_add(mat->rotation, mat->rotation, rotation);
}

void model_mat_reset(ModelMat* mat)
{
    if (!mat)return;
    memset(mat, 0, sizeof(ModelMat));
    gfc_matrix4_identity(mat->mat);
    mat->scale = gfc_vector3d(1, 1, 1);
    mat->scaleDelta = gfc_vector3d(1, 1, 1);
}

void model_mat_extract_vectors(ModelMat* mat)
{
    if (!mat)return;
    gfc_matrix4_to_vectors(
        mat->mat,
        &mat->position,
        &mat->rotation,
        &mat->scale);
}

void model_mat_set_matrix(ModelMat* mat)
{
    if (!mat)return;
    gfc_matrix4_from_vectors(
        mat->mat,
        mat->position,
        mat->rotation,
        mat->scale);
}

void model_mat_free(ModelMat* mat)
{
    if (!mat)return;
    if (mat->model)model_free(mat->model);
    free(mat);
}

SJson* model_mat_save(ModelMat* mat, Bool updateFirst)
{
    SJson* json;
    if (!mat)return NULL;
    json = sj_object_new();
    if (!json)return NULL;
    if (updateFirst)
    {
        model_mat_extract_vectors(mat);
    }
    if (mat->model)sj_object_insert(json, "model", sj_new_str(mat->model->filename));
    sj_object_insert(json, "position", sj_vector3d_new(mat->position));
    sj_object_insert(json, "rotation", sj_vector3d_new(mat->rotation));
    sj_object_insert(json, "scale", sj_vector3d_new(mat->scale));
    sj_object_insert(json, "positionDelta", sj_vector3d_new(mat->positionDelta));
    sj_object_insert(json, "rotationDelta", sj_vector3d_new(mat->rotationDelta));
    sj_object_insert(json, "scaleDelta", sj_vector3d_new(mat->scaleDelta));
    return json;
}

void mat_from_parent(
    GFC_Matrix4 out,
    GFC_Matrix4 parent,
    GFC_Vector3D position,
    GFC_Vector3D rotation,
    GFC_Vector3D scale)
{
    GFC_Matrix4 temp;
    gfc_matrix4_from_vectors(temp, position, rotation, scale);
    gfc_matrix4_multiply(out, temp, parent);
}


void model_mat_parse(ModelMat* mat, SJson* config)
{
    const char* str;
    if (!mat)return;
    if (!config)return;
    gfc_matrix4_identity(mat->mat);
    str = sj_object_get_value_as_string(config, "model");
    if (str)mat->model = model_load(str);
    sj_value_as_vector3d(sj_object_get_value(config, "position"), &mat->position);
    sj_value_as_vector3d(sj_object_get_value(config, "rotation"), &mat->rotation);
    sj_value_as_vector3d(sj_object_get_value(config, "positionDelta"), &mat->positionDelta);
    sj_value_as_vector3d(sj_object_get_value(config, "rotationDelta"), &mat->rotationDelta);
    sj_value_as_vector3d(sj_object_get_value(config, "scaleDelta"), &mat->scaleDelta);
    gfc_vector3d_scale(mat->rotation, mat->rotation, GFC_DEGTORAD);//config file is in degrees
    gfc_vector3d_scale(mat->rotationDelta, mat->rotationDelta, GFC_DEGTORAD);//config file is in degrees
    sj_value_as_vector3d(sj_object_get_value(config, "scale"), &mat->scale);
}

ModelMat* model_mat_new()
{
    ModelMat* modelMat;
    modelMat = gfc_allocate_array(sizeof(ModelMat), 1);
    if (!modelMat)return NULL;
    gfc_matrix4_identity(modelMat->mat);
    gfc_vector3d_set(modelMat->scale, 1, 1, 1);
    gfc_vector3d_set(modelMat->scaleDelta, 1, 1, 1);
    return modelMat;
}

MeshUBO model_get_sky_ubo(
    GFC_Matrix4 modelMat,
    GFC_Vector4D colorMod)
{
    ModelViewProjection mvp;
    MeshUBO modelUBO;

    mvp = gf3d_vgraphics_get_mvp();

    gfc_matrix4_copy(modelUBO.model, modelMat);
    gfc_matrix4_copy(modelUBO.view, mvp.view);
    modelUBO.view[0][3] = 0;
    modelUBO.view[1][3] = 0;
    modelUBO.view[2][3] = 0;
    modelUBO.view[3][0] = 0;
    modelUBO.view[3][1] = 0;
    modelUBO.view[3][2] = 0;
    gfc_matrix4_copy(modelUBO.proj, mvp.proj);
    gfc_vector4d_copy(modelUBO.color, colorMod);
    return modelUBO;
}

MeshUBO model_get_highlight_ubo(
    GFC_Matrix4 modelMat,
    GFC_Color highlightColor)
{
    ModelViewProjection mvp;
    MeshUBO modelUBO = { 0 };
    GFC_Vector4D color = gfc_color_to_vector4f(highlightColor);
    mvp = gf3d_vgraphics_get_mvp();

    gfc_matrix4_copy(modelUBO.model, modelMat);
    gfc_matrix4_copy(modelUBO.view, mvp.view);
    gfc_matrix4_copy(modelUBO.proj, mvp.proj);

    gfc_vector4d_copy(modelUBO.color, color);
    return modelUBO;
}

Pipeline* model_get_pipeline()
{
    return model_manager.pipe;
}

void model_draw_all_meshes(
    Model* model,
    GFC_Matrix4 modelMat,
    GFC_Color colorMod,
    LightUBO* lighting,
    Uint32 frame,
    Uint8       useHighlight,
    GFC_Color   highlightColor)
{
    model_draw_all_meshes_armature(
        model,
        modelMat,
        colorMod,
        lighting,
        model->armature,
        frame,
        useHighlight,
        highlightColor);
}

void model_draw_all_meshes_armature(
    Model* model,
    GFC_Matrix4 modelMat,
    GFC_Color colorMod,
    LightUBO* lighting,
    Armature3D* armature,
    Uint32 frame,
    Uint8       useHighlight,
    GFC_Color   highlightColor)
{
    int i, c;
    if (!model)return;
    c = gfc_list_get_count(model->mesh_list);
    for (i = 0; i < c; i++)
    {
        model_draw_armature_frame(model, i, modelMat, colorMod, lighting, armature, frame, useHighlight, highlightColor);
    }
}


void model_draw(
    Model* model,
    GFC_Matrix4 modelMat,
    GFC_Color   colorMod,
    LightUBO* lighting,
    Uint32      frame,
    Uint8       useHighlight,
    GFC_Color   highlightColor)
{
    model_armature_draw(
        model,
        modelMat,
        colorMod,
        lighting,
        model->armature,
        frame,
        useHighlight,
        highlightColor);
}

void model_armature_draw(
    Model* model,
    GFC_Matrix4 modelMat,
    GFC_Color   colorMod,
    LightUBO* lighting,
    Armature3D* armature,
    Uint32 frame,
    Uint8       useHighlight,
    GFC_Color   highlightColor)
{
    if (!model)return;
    if (model->mesh_as_frame)
    {
        model_draw_armature_frame(
            model,
            frame,
            modelMat,
            colorMod,
            lighting,
            armature,
            0,
            useHighlight,
            highlightColor);
        return;
    }
    model_draw_all_meshes_armature(
        model,
        modelMat,
        colorMod,
        lighting,
        armature,
        frame,
        useHighlight,
        highlightColor);
}


void model_draw_index(
    Model* model,
    Uint32 index,
    GFC_Matrix4 modelMat,
    GFC_Color   colorMod,
    LightUBO* lighting,
    Uint32 frame,
    Uint8       useHighlight,
    GFC_Color   highlightColor)
{
    model_draw_armature_frame(
        model,
        index,
        modelMat,
        colorMod,
        lighting,
        model->armature,
        frame,
        useHighlight,
        highlightColor);
}

void model_draw_armature_frame(
    Model* model,
    Uint32      index,
    GFC_Matrix4 modelMat,
    GFC_Color   colorMod,
    LightUBO* lighting,
    Armature3D* armature,
    Uint32      frame,
    Uint8       useHighlight,
    GFC_Color   highlightColor)
{
    Mesh* mesh;
    GFC_Matrix4 matrix = { 0 };
    GFC_Vector4D modColor = { 0 };
    ModelUBO uboData = { 0 };
    Texture* texture;
    if (!model_manager.initialized)return;
    if (!model)return;
    mesh = gfc_list_get_nth(model->mesh_list, index);
    if (!mesh)return;

    //factor in the matrix loaded from disk
    gfc_matrix4_multiply(matrix, model->matrix, modelMat);

    uboData.mesh = gf3d_mesh_get_ubo(matrix, colorMod);

    if (lighting)
    {
        memcpy(&uboData.lights, lighting, sizeof(LightUBO));
    }
    else
    {
        uboData.lights = gf3d_light_get_global_lights_ubo();
        if (uboData.lights.flags.x == 0)
        {
            uboData.lights.lights[0].color = gfc_vector4d(1, 1, 1, 1);
            uboData.lights.lights[0].direction = gfc_vector4d(0, 0, -1, 1);
            uboData.lights.lights[0].ambientCoefficient = 1.0f;
            uboData.lights.lights[0].brightness = 1.0f;
            uboData.lights.flags.x = 1.0f;
        }
    }

    if (model->material)
    {
        uboData.material = gf3d_material_get_ubo(model->material);
        modColor = gfc_color_to_vector4f(colorMod);
        //modulate the diffuse color based on input colorMod
        gfc_vector4d_scale_by(uboData.material.diffuse, uboData.material.diffuse, modColor);
    }
    else uboData.material = gf3d_material_make_basic_ubo(colorMod);
    if (armature)
    {
        uboData.armature = gf3d_armature_get_ubo(armature, frame);
        uboData.flags.x = 1;
    }
    if (!model->texture)
    {
        texture = model_manager.defaultTexture;
    }
    else texture = model->texture;
    // queue up a render for batch rendering
    if ((uboData.material.diffuse.w * uboData.material.transparency) >= 1.0)
    {
        gf3d_mesh_queue_render_multi(mesh, model_manager.pipe, &uboData, model->textures, model->textureCount, texture);
    }
    else
    {
        uboData.flags.y = 1.0;
        gf3d_mesh_queue_render_multi(mesh, gf3d_mesh_get_alpha_pipeline(), &uboData, model->textures, model->textureCount, texture);
        uboData.flags.y = 0;
    }

    if (useHighlight)
    {
        if (armature)
        {
            uboData.flags.x = 1;
        }
        uboData.mesh.color = gfc_color_to_vector4f(highlightColor);
        gf3d_mesh_queue_render_multi(mesh, gf3d_mesh_get_highlight_pipeline(), &uboData, model->textures, model->textureCount, texture);
    }
}

void model_draw_sky(Model* model, GFC_Matrix4 modelMat, GFC_Color color)
{
    Mesh* mesh;
    GFC_Matrix4 matrix = { 0 };
    Texture* texture;
    MeshUBO uboData = { 0 };
    if (!model_manager.initialized)return;
    if (!model)return;
    gfc_matrix4_multiply(matrix, model->matrix, modelMat);
    uboData = model_get_sky_ubo(matrix, gfc_color_to_vector4f(color));
    if (!model->texture)
    {
        texture = model_manager.defaultTexture;
    }
    else texture = model->texture;
    // queue up a render for batch rendering
    mesh = gfc_list_get_nth(model->mesh_list, 0);

    gf3d_mesh_queue_render_multi(mesh, gf3d_mesh_get_sky_pipeline(), &uboData, model->textures, model->textureCount, texture);
}

/*eol@eof*/