#include "simple_logger.h"

#include "gf3d_lights.h"

#include "model.h"
#include "draw_3d.h"

typedef struct
{
    Model* cube;
    Model* icube;
    Model* sphere;
    Model* isphere;
    Model* icylinder;
}Draw3DManager;

static Draw3DManager draw_3d_manager = { 0 };

void draw_3d_close()
{
    model_free(draw_3d_manager.cube);
    model_free(draw_3d_manager.icube);
    model_free(draw_3d_manager.sphere);
    model_free(draw_3d_manager.isphere);
    model_free(draw_3d_manager.icylinder);
}

void draw_3d_init()
{
    draw_3d_manager.cube = model_load_full("models/primitives/cube.obj", "models/primitives/flatwhite.png");
    draw_3d_manager.icube = model_load_full("models/primitives/icube.obj", "models/primitives/flatwhite.png");
    draw_3d_manager.sphere = model_load_full("models/primitives/sphere.obj", "models/primitives/flatwhite.png");
    draw_3d_manager.isphere = model_load_full("models/primitives/isphere.obj", "models/primitives/flatwhite.png");
    draw_3d_manager.icylinder = model_load_full("models/primitives/icylinder.obj", "models/primitives/flatwhite.png");

    atexit(draw_3d_close);
}

void draw_3d_edge_3d(GFC_Edge3D edge, GFC_Vector3D position, GFC_Vector3D rotation, GFC_Vector3D scale, float radius, GFC_Color color)
{
    Mesh* mesh;
    GFC_Matrix4 modelMat;
    GFC_Vector3D v, angles;
    float d;
    LightUBO light_ubo;

    if (!radius)return;// zero radius doesn't draw anyway

    if (!draw_3d_manager.icylinder)return;
    //calculate rotation of the gfc_vector from a to b
    gfc_vector3d_sub(v, edge.b, edge.a);// gfc_vector from a to b
    gfc_vector3d_angles(v, &angles);//rotation from a to b
    //angles.y -= GFC_HALF_PI;

    //z scale based on gfc_vector length
    d = gfc_vector3d_magnitude(v);
    if (!d)return;// can't draw a zero length edge
    mesh = gfc_list_get_nth(draw_3d_manager.icylinder->mesh_list, 0);
    scale.x *= d / mesh->bounds.w;
    // y and z scale based on radius
    scale.y *= radius / mesh->bounds.h;
    scale.z *= radius / mesh->bounds.d;

    gfc_matrix4_from_vectors(
        modelMat,
        gfc_vector3d(position.x + edge.a.x, position.y + edge.a.y, position.z + edge.a.z),
        gfc_vector3d(rotation.x + angles.x, rotation.y + angles.y, rotation.z + angles.z),
        scale);
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.icylinder, modelMat, color, &light_ubo, 0, 0, GFC_COLOR_BLACK);
}

void draw_3d_cube(GFC_Box cube, GFC_Color colorMod)
{
    GFC_Matrix4 mat;
    LightUBO light_ubo;

    gfc_matrix4_from_vectors(
        mat,
        gfc_vector3d(cube.x + cube.w * 0.5, cube.y + cube.h * 0.5, cube.z + cube.d * 0.5),
        gfc_vector3d(0, 0, 0),
        gfc_vector3d(cube.w, cube.h, cube.d)
    );
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.cube, mat, gfc_color(0, 0, 0, 0), &light_ubo, 0, 1, colorMod);
}

void draw_3d_cube_wireframe(GFC_Box cube, GFC_Vector3D position, GFC_Vector3D rotation, GFC_Vector3D scale, GFC_Color color)
{
    GFC_Matrix4 modelMat;
    LightUBO light_ubo;

    gfc_matrix4_from_vectors(
        modelMat,
        gfc_vector3d(position.x + cube.x, position.y + cube.y, position.z + cube.z),
        rotation,
        gfc_vector3d(scale.x * cube.w, scale.y * cube.h, scale.z * cube.d));
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.icube, modelMat, gfc_color(0, 0, 0, 0), &light_ubo, 0, 1, color);
}

void draw_3d_box_wireframe(GFC_Box cube, GFC_Color color)
{
    GFC_Vector3D center;
    GFC_Matrix4 modelMat;
    LightUBO light_ubo;

    center.x = cube.x + (cube.w * 0.5);
    center.y = cube.y + (cube.h * 0.5);
    center.z = cube.z + (cube.d * 0.5);

    gfc_matrix4_from_vectors(
        modelMat,
        center,
        gfc_vector3d(0, 0, 0),
        gfc_vector3d(cube.w, cube.h, cube.d));
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.icube, modelMat, gfc_color(0, 0, 0, 0), &light_ubo, 0, 1, color);
}


void draw_3d_cube_solid(GFC_Box cube, GFC_Vector3D position, GFC_Vector3D rotation, GFC_Vector3D scale, GFC_Color color)
{
    GFC_Matrix4 modelMat;
    LightUBO light_ubo;

    gfc_matrix4_from_vectors(
        modelMat,
        gfc_vector3d(position.x + cube.x, position.y + cube.y, position.z + cube.z),
        rotation,
        gfc_vector3d(scale.x * cube.w, scale.y * cube.h, scale.z * cube.d));
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.cube, modelMat, color, &light_ubo, 0, 0, GFC_COLOR_BLACK);
}


void draw_3d_sphere_wireframe(GFC_Sphere sphere, GFC_Vector3D position, GFC_Vector3D rotation, GFC_Vector3D scale, GFC_Color color)
{
    GFC_Matrix4 modelMat;
    LightUBO light_ubo;

    gfc_matrix4_from_vectors(
        modelMat,
        gfc_vector3d(position.x + sphere.x, position.y + sphere.y, position.z + sphere.z),
        rotation,
        gfc_vector3d(scale.x * sphere.r, scale.y * sphere.r, scale.z * sphere.r));
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.isphere, modelMat, gfc_color(0, 0, 0, 0), &light_ubo, 0, 1, color);
}

void draw_3d_sphere_solid(GFC_Sphere sphere, GFC_Vector3D position, GFC_Vector3D rotation, GFC_Vector3D scale, GFC_Color color, GFC_Color ambient)
{
    GFC_Matrix4 modelMat;
    LightUBO light_ubo;

    gfc_matrix4_from_vectors(
        modelMat,
        gfc_vector3d(position.x + sphere.x, position.y + sphere.y, position.z + sphere.z),
        rotation,
        gfc_vector3d(scale.x * sphere.r, scale.y * sphere.r, scale.z * sphere.r));
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.sphere, modelMat, color, &light_ubo, 0, 0, GFC_COLOR_BLACK);
}


void draw_3d_circle(GFC_Circle circle, GFC_Vector3D position, GFC_Vector3D rotation, GFC_Vector3D scale, GFC_Color color)
{
    GFC_Matrix4 modelMat;
    Mesh* mesh;
    LightUBO light_ubo;

    mesh = gfc_list_get_nth(draw_3d_manager.sphere->mesh_list, 0);

    circle.r /= mesh->bounds.w;

    gfc_matrix4_from_vectors(
        modelMat,
        gfc_vector3d(position.x + circle.x, position.y + circle.y, position.z),
        rotation,
        gfc_vector3d(scale.x * circle.r, scale.y * circle.r, scale.z * circle.r));
    light_ubo = gf3d_light_get_global_lights_ubo();
    model_draw(draw_3d_manager.sphere, modelMat, GFC_COLOR_BLACK, &light_ubo, 0, 1, color);
}



/*eol@eof*/