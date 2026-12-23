"""
无头生成 S1 最小灰盒测试场 /Game/Dev/L_CombatGym。

用法（见 Docs/HANDOFF_CombatSlice.md）：
  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript=Tools/ue/make_combat_gym.py -unattended -nopause -nosplash

生成内容：
  - 30m x 30m 地板（z=0 为地面）
  - 四面边界墙（高 4m）
  - 基础光照：平行光 + 天空光 + 天空大气
  - 训练假人（/Script/train.TrainDummy，位于原点）
  - 4 个 PlayerStart（X=-800，Y=-300/-100/100/300）
"""

import unreal

MAP_PATH = "/Game/Dev/L_CombatGym"
MAP_DIR = "/Game/Dev"
ARENA_HALF = 1500.0  # 30m x 30m
WALL_HEIGHT = 400.0


def log(msg):
    unreal.log("[make_combat_gym] " + str(msg))


def spawn(actor_class, location, pitch=0.0, yaw=0.0, roll=0.0, label=None):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        actor_class,
        unreal.Vector(location[0], location[1], location[2]),
        unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll),
    )
    if actor is None:
        raise RuntimeError("spawn failed: %s" % actor_class)
    if label:
        actor.set_actor_label(label)
    return actor


def make_box(cube_mesh, center, scale, label):
    actor = spawn(unreal.StaticMeshActor, center, label=label)
    smc = actor.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    smc.set_static_mesh(cube_mesh)
    actor.set_actor_scale3d(unreal.Vector(scale[0], scale[1], scale[2]))
    return actor


def main():
    cube_mesh = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    if cube_mesh is None:
        raise RuntimeError("cube mesh not found")

    unreal.EditorAssetLibrary.make_directory(MAP_DIR)

    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("new_blank_map failed")
    log("blank map created")

    # 地板：3000 x 3000 x 20，顶面在 z=0
    make_box(cube_mesh, (0.0, 0.0, -10.0), (30.0, 30.0, 0.2), "Floor")

    # 四面墙：厚 20，高 400
    make_box(cube_mesh, (ARENA_HALF, 0.0, WALL_HEIGHT * 0.5), (0.2, 30.0, 4.0), "Wall_XPlus")
    make_box(cube_mesh, (-ARENA_HALF, 0.0, WALL_HEIGHT * 0.5), (0.2, 30.0, 4.0), "Wall_XMinus")
    make_box(cube_mesh, (0.0, ARENA_HALF, WALL_HEIGHT * 0.5), (30.0, 0.2, 4.0), "Wall_YPlus")
    make_box(cube_mesh, (0.0, -ARENA_HALF, WALL_HEIGHT * 0.5), (30.0, 0.2, 4.0), "Wall_YMinus")

    # 基础光照
    try:
        dl = spawn(unreal.DirectionalLight, (0.0, 0.0, 800.0), pitch=-50.0, yaw=-35.0, label="Sun")
        dlc = dl.get_component_by_class(unreal.DirectionalLightComponent)
        dlc.set_mobility(unreal.ComponentMobility.MOVABLE)
        dlc.set_editor_property("intensity", 8.0)
    except Exception as exc:  # noqa: BLE001
        log("directional light setup warning: %s" % exc)

    try:
        sky = spawn(unreal.SkyAtmosphere, (0.0, 0.0, 0.0), label="SkyAtmosphere")
    except Exception as exc:  # noqa: BLE001
        log("sky atmosphere warning: %s" % exc)

    try:
        sl = spawn(unreal.SkyLight, (0.0, 0.0, 500.0), label="SkyLight")
        slc = sl.get_component_by_class(unreal.SkyLightComponent)
        slc.set_mobility(unreal.ComponentMobility.MOVABLE)
        slc.set_editor_property("real_time_capture", True)
    except Exception as exc:  # noqa: BLE001
        log("sky light warning: %s" % exc)

    # 训练假人：胶囊半高 90 -> 站在地面 z=90
    dummy_class = unreal.load_class(None, "/Script/train.TrainDummy")
    if dummy_class is None:
        raise RuntimeError("TrainDummy class not found (module not compiled?)")
    spawn(dummy_class, (0.0, 0.0, 90.0), label="TrainingDummy")

    # 4 个出生点
    for idx, y in enumerate((-300.0, -100.0, 100.0, 300.0)):
        spawn(unreal.PlayerStart, (-800.0, y, 100.0), label="PlayerStart_%d" % idx)

    saved = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)
    log("save_map -> %s" % saved)
    if not saved:
        raise RuntimeError("save_map failed")


main()
log("DONE")
