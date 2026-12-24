"""Builds /Game/Generated from the files in Assets/.

Runs by itself the first time the project is opened (see init_unreal.py).
To run it again, switch the Output Log's input box to Python and enter:
import carassets; carassets.prepare()
"""
import itertools
import json
import os
import traceback

import unreal

VERSION = "1"
ROOT = "/Game/Generated"
SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Assets")
STAMP = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Generated", "version.txt")

MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
EAL = unreal.EditorAssetLibrary


def prepare_if_needed():
    if os.path.exists(STAMP):
        with open(STAMP) as f:
            if f.read().strip() == VERSION:
                return
    prepare()


def prepare():
    try:
        _build()
    except Exception:
        unreal.log_error("Preparing the cars and scenery failed:\n" + traceback.format_exc())
        unreal.EditorDialog.show_message(
            "Coastline Drift",
            "車と景色の準備に失敗しました。仮の見た目でなら遊べます。\n"
            "~/Library/Logs/Unreal Engine/CarGameEditor の中の CarGame.log を開発者(またはClaude)に見せてください。",
            unreal.AppMsgType.OK)
        return
    unreal.log("Cars and scenery are ready.")
    unreal.EditorDialog.show_message(
        "Coastline Drift", "車と景色の準備ができました。\n再生ボタン(Play)を押すと遊べます。",
        unreal.AppMsgType.OK, message_category=unreal.AppMsgCategory.SUCCESS)


# --- importing -----------------------------------------------------------

def _import(path, folder):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def _find(folder, kind):
    for path in EAL.list_assets(folder, recursive=True):
        asset = EAL.load_asset(path)
        if isinstance(asset, kind):
            return asset
    raise RuntimeError("No %s was imported into %s" % (kind.__name__, folder))


def _texture(path):
    name = os.path.splitext(os.path.basename(path))[0]
    folder = "%s/Textures/%s" % (ROOT, name)
    _import(path, folder)
    texture = _find(folder, unreal.Texture2D)
    compression = unreal.TextureCompressionSettings
    if name.endswith("_N"):
        texture.set_editor_property("compression_settings", compression.TC_NORMALMAP)
        texture.set_editor_property("srgb", False)
    elif name.endswith("_M"):
        texture.set_editor_property("compression_settings", compression.TC_MASKS)
        texture.set_editor_property("srgb", False)
    else:
        texture.set_editor_property("compression_settings", compression.TC_DEFAULT)
        texture.set_editor_property("srgb", True)
    return texture


def _corners(low, high, rotator):
    points = [unreal.MathLibrary.greater_greater_vector_rotator(unreal.Vector(*p), rotator)
              for p in itertools.product(*zip(low, high))]
    axes = [[getattr(p, a) for p in points] for a in ("x", "y", "z")]
    return [min(a) for a in axes], [max(a) for a in axes]


def _mesh(name, group, wanted, material):
    """Imports a mesh; returns it with the rotation that makes it face +X, Z up."""
    folder = "%s/Meshes/%s" % (ROOT, name)
    _import(os.path.join(SOURCE, group, name + ".glb"), folder)
    mesh = _find(folder, unreal.StaticMesh)
    mesh.set_material(0, material)

    box = mesh.get_bounding_box()
    low, high = [box.min.x, box.min.y, box.min.z], [box.max.x, box.max.y, box.max.z]
    best = None
    for pitch, yaw, roll in itertools.product((0, 90, -90, 180), (0, 90, -90, 180), (0, 90, -90, 180)):
        rotator = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
        a, b = _corners(low, high, rotator)
        error = sum(abs(p - q) for p, q in zip(a + b, wanted[0] + wanted[1])) + 0.001 * (abs(pitch) + abs(yaw) + abs(roll))
        if best is None or error < best[0]:
            best = (error, rotator)
    unreal.log("%s: size error %.2f cm, rotation %s" % (name, best[0], best[1]))
    if best[0] > 20.0:
        raise RuntimeError("%s was imported with an unexpected size: %s %s" % (name, low, high))

    try:  # Simpler versions for distant cars. Nice to have only.
        editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        steps = [unreal.StaticMeshReductionSettings(p, s) for p, s in ((1.0, 1.0), (0.4, 0.2), (0.15, 0.07))]
        editor.set_lods(mesh, unreal.StaticMeshReductionOptions(False, steps))
    except Exception as error:
        unreal.log_warning("No simpler versions for %s: %s" % (name, error))
    return mesh, best[1]


# --- materials -----------------------------------------------------------

class Graph:
    """A small helper around the material editing functions."""

    def __init__(self, name):
        path = "%s/Materials/%s" % (ROOT, name)
        if EAL.does_asset_exist(path):
            self.material = EAL.load_asset(path)
            MEL.delete_all_material_expressions(self.material)
        else:
            self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                name, ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
        self.count = 0

    def node(self, kind, inputs=None, **properties):
        cls = getattr(unreal, "MaterialExpression" + kind)
        node = MEL.create_material_expression(self.material, cls, -300 * (1 + self.count // 6), 200 * (self.count % 6))
        self.count += 1
        for key, value in properties.items():
            node.set_editor_property(key, value)
        for index, source in (inputs or {}).items():
            source, output = source if isinstance(source, tuple) else (source, "")
            pins = [str(n) for n in MEL.get_material_expression_input_names(node)]
            if not MEL.connect_material_expressions(source, output, node, pins[index]):
                raise RuntimeError("Could not connect input %s of %s" % (pins[index], kind))
        return node

    def out(self, source, prop, output=""):
        if not MEL.connect_material_property(source, output, prop):
            raise RuntimeError("Could not connect %s of %s" % (prop, self.material.get_name()))

    def value(self, number, prop):
        self.out(self.node("Constant", r=number), prop)

    def uv(self, scale=1.0):
        return self.node("TextureCoordinate", u_tiling=scale, v_tiling=scale)

    def sample(self, texture, uv=None, kind="COLOR"):
        return self.node("TextureSample", {0: uv} if uv else None, texture=texture,
                         sampler_type=getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + kind))

    def channel(self, source, name):
        return self.node("ComponentMask", {0: source}, r=name == "r", g=name == "g", b=name == "b", a=False)

    def multiply(self, a, b):
        return self.node("Multiply", {0: a, 1: b})

    def lerp(self, a, b, alpha):
        return self.node("LinearInterpolate", {0: a, 1: b, 2: alpha})

    def constant(self, number):
        return self.node("Constant", r=number)

    def broken_up(self, texture):
        # A second, much larger copy hides the repeating pattern.
        return self.lerp(self.sample(texture, self.uv()), self.sample(texture, self.uv(0.13)), self.constant(0.4))

    def done(self):
        MEL.recompile_material(self.material)
        return self.material


def _car_material(name, tex, normal=True):
    g = Graph("M_" + name)
    packed = g.sample(tex["T_%s_M" % name], kind="MASKS")  # paint mask, roughness, metal
    tint = g.node("VectorParameter", parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    color = g.sample(tex["T_%s_D" % name])
    g.out(g.lerp(color, g.multiply(color, tint), g.channel(packed, "r")), MP.MP_BASE_COLOR)
    g.out(g.channel(packed, "g"), MP.MP_ROUGHNESS)
    g.out(g.channel(packed, "b"), MP.MP_METALLIC)
    if normal:
        g.out(g.sample(tex["T_%s_N" % name], kind="NORMAL"), MP.MP_NORMAL)
    return g.done()


def _simple_material(name, texture, roughness, normal=None, broken_up=False):
    g = Graph(name)
    g.out(g.broken_up(texture) if broken_up else g.sample(texture), MP.MP_BASE_COLOR)
    g.value(roughness, MP.MP_ROUGHNESS)
    if normal:
        g.out(g.sample(normal, kind="NORMAL"), MP.MP_NORMAL)
    return g.done()


def _course_materials(tex):
    _simple_material("M_Road", tex["T_Road_D"], 0.75, tex["T_Road_N"], broken_up=True)
    _simple_material("M_Concrete", tex["T_Concrete_D"], 0.8)
    _simple_material("M_FacadeA", tex["T_FacadeA_D"], 0.6)
    _simple_material("M_FacadeB", tex["T_FacadeB_D"], 0.6)

    # Grass, with rock and sand mixed in by the mesh's vertex colours.
    g = Graph("M_Ground")
    weights = g.node("VertexColor")
    color = g.lerp(g.broken_up(tex["T_Grass_D"]), g.sample(tex["T_Rock_D"], g.uv(0.2)), g.channel(weights, "r"))
    g.out(g.lerp(color, g.sample(tex["T_Sand_D"]), g.channel(weights, "g")), MP.MP_BASE_COLOR)
    g.out(g.sample(tex["T_Grass_N"], kind="NORMAL"), MP.MP_NORMAL)
    g.value(0.95, MP.MP_ROUGHNESS)
    g.done()

    # Two wave patterns drifting across each other.
    g = Graph("M_Sea")
    g.out(g.node("Constant3Vector", constant=unreal.LinearColor(0.004, 0.06, 0.11, 1)), MP.MP_BASE_COLOR)
    g.value(0.12, MP.MP_ROUGHNESS)
    waves = [g.sample(tex["T_Water_N"], g.node("Panner", {0: g.uv(scale)}, speed_x=x, speed_y=y), "NORMAL")
             for scale, x, y in ((1.0, 0.02, 0.012), (0.23, -0.006, 0.009))]
    g.out(g.lerp(waves[0], waves[1], g.constant(0.5)), MP.MP_NORMAL)
    g.done()

    g = Graph("M_Foliage")
    g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    g.material.set_editor_property("opacity_mask_clip_value", 0.35)
    leaves = g.sample(tex["T_Trees"])
    g.out(leaves, MP.MP_BASE_COLOR)
    g.out(leaves, MP.MP_OPACITY_MASK, "A")
    # Light passing through the leaves keeps the shaded side from going black.
    g.out(g.multiply(leaves, g.constant(0.25)), MP.MP_EMISSIVE_COLOR)
    g.value(0.9, MP.MP_ROUGHNESS)
    g.value(0.1, MP.MP_SPECULAR)
    g.done()

    g = Graph("M_Sky")
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.material.set_editor_property("is_sky", True)
    brightness = g.node("ScalarParameter", parameter_name="Brightness", default_value=2.0)
    g.out(g.multiply(g.sample(tex["T_Sky"]), brightness), MP.MP_EMISSIVE_COLOR)
    g.done()


# --- everything ----------------------------------------------------------

def _build():
    with open(os.path.join(SOURCE, "assets.json")) as f:
        spec = json.load(f)
    pictures = [os.path.join(SOURCE, group, name) for group in ("Cars", "Course")
                for name in sorted(os.listdir(os.path.join(SOURCE, group))) if name.endswith((".jpg", ".png"))]

    with unreal.ScopedSlowTask(len(pictures) + 6, "車と景色を準備しています(初回だけ)") as progress:
        progress.make_dialog(False)
        tex = {}
        for path in pictures:
            progress.enter_progress_frame(1, os.path.basename(path))
            tex[os.path.splitext(os.path.basename(path))[0]] = _texture(path)

        progress.enter_progress_frame(1, "Course")
        _course_materials(tex)
        boulder = _simple_material("M_Boulder", tex["T_Boulder_D"], 0.9, tex["T_Boulder_N"])
        boulder.set_editor_property("used_with_instanced_static_meshes", True)
        MEL.recompile_material(boulder)
        rock, _ = _mesh("SM_Rock", "Course", spec["bounds"]["SM_Rock"], boulder)

        progress.enter_progress_frame(1, "Wheel")
        wheel, wheel_turn = _mesh("SM_Wheel", "Cars", spec["bounds"]["SM_Wheel"], _car_material("Wheel", tex, normal=False))

        for name, car in spec["cars"].items():
            progress.enter_progress_frame(1, name)
            body, body_turn = _mesh("SM_" + name, "Cars", spec["bounds"]["SM_" + name], _car_material(name, tex))
            _car_data(name, car, body, body_turn, wheel, wheel_turn)

        progress.enter_progress_frame(1, "Save")
        if not EAL.save_directory(ROOT, only_if_is_dirty=False, recursive=True):
            raise RuntimeError("Could not save " + ROOT)
    with open(STAMP, "w") as f:
        f.write(VERSION)


def _car_data(name, car, body, body_turn, wheel, wheel_turn):
    path = "%s/Cars/DA_%s" % (ROOT, name)
    if EAL.does_asset_exist(path):
        data = EAL.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.CarVisualData)
        data = unreal.AssetToolsHelpers.get_asset_tools().create_asset("DA_" + name, ROOT + "/Cars", unreal.CarVisualData, factory)
    x, y, r = car["half_wheelbase"], car["half_track"], car["wheel_radius"]
    # The scale applies before the turn, so give it in the imported mesh's axes.
    sx, sy, sz = car["wheel_scale"]
    axis = unreal.MathLibrary.less_less_vector_rotator(unreal.Vector(0, 1, 0), wheel_turn)
    scale = unreal.Vector(*[sy if abs(v) > 0.5 else sx for v in (axis.x, axis.y, axis.z)])
    data.set_editor_property("body_mesh", body)
    data.set_editor_property("body_transform", unreal.Transform(rotation=body_turn))
    data.set_editor_property("tint_parameter", "Tint")
    data.set_editor_property("wheel_mesh", wheel)
    data.set_editor_property("wheel_transform", unreal.Transform(rotation=wheel_turn, scale=scale))
    data.set_editor_property("flip_right_wheels", True)
    data.set_editor_property("wheel_positions", [unreal.Vector(a, b, r) for a, b in ((x, -y), (x, y), (-x, -y), (-x, y))])
    data.set_editor_property("wheel_radius", r)
