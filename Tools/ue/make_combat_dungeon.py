"""
无头生成 S4 灰盒副本地图 /Game/Dev/L_CombatDungeon。

用法：
  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript=Tools/ue/make_combat_dungeon.py -unattended -nopause -nosplash

生成内容（与 TrainGameModeS4.cpp InitDungeonWorld 的坐标约定一致）：
  - 初始房间 X∈[-1000,1000] Y∈[-1000,600]
  - 走廊 X∈[-200,200] Y∈[600,1000]（连接门洞）
  - 战斗房间 X∈[-1200,1200] Y∈[1000,3200]
  - 地板/墙 高 4m，基础光照，4 个 PlayerStart（初始房间内）
  - 另允许普通 PlayerStart 生成：GameMode 会在检查点位置出生玩家。
"""

import unreal

MAP_PATH = "/Game/Dev/L_CombatDungeon"
MAP_DIR = "/Game/Dev"
WALL_HEIGHT = 400.0
WALL_THICK = 20.0
FLOOR_THICK = 20.0


def log(msg):
    unreal.log("[make_combat_dungeon] " + str(msg))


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


def box_span(cube_mesh, center, size_x, size_y, size_z, label):
    """size 单位为 cm（与引擎坐标）；Cube 基础 100cm，因此缩放 = size/100。"""
    return make_box(cube_mesh, center, (size_x / 100.0, size_y / 100.0, size_z / 100.0), label)


def main():
    cube_mesh = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    if cube_mesh is None:
        raise RuntimeError("cube mesh not found")

    unreal.EditorAssetLibrary.make_directory(MAP_DIR)

    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("new_blank_map failed")
    log("blank map created")

    # 地板（顶面 z=0）
    box_span(cube_mesh, (0.0, -200.0, -FLOOR_THICK * 0.5), 2000.0, 1600.0, FLOOR_THICK, "Floor_Initial")
    box_span(cube_mesh, (0.0, 800.0, -FLOOR_THICK * 0.5), 400.0, 400.0, FLOOR_THICK, "Floor_Corridor")
    box_span(cube_mesh, (0.0, 2100.0, -FLOOR_THICK * 0.5), 2400.0, 2200.0, FLOOR_THICK, "Floor_Battle")

    # 初始房间墙
    box_span(cube_mesh, (-1000.0 - WALL_THICK * 0.5, -200.0, WALL_HEIGHT * 0.5), WALL_THICK, 1600.0, WALL_HEIGHT, "Wall_Initial_West")
    box_span(cube_mesh, (1000.0 + WALL_THICK * 0.5, -200.0, WALL_HEIGHT * 0.5), WALL_THICK, 1600.0, WALL_HEIGHT, "Wall_Initial_East")
    box_span(cube_mesh, (0.0, -1000.0 - WALL_THICK * 0.5, WALL_HEIGHT * 0.5), 2000.0 + WALL_THICK * 2.0, WALL_THICK, WALL_HEIGHT, "Wall_Initial_South")
    # 北墙留门洞 X∈[-200,200]
    box_span(cube_mesh, (-600.0, 600.0 + WALL_THICK * 0.5, WALL_HEIGHT * 0.5), 800.0, WALL_THICK, WALL_HEIGHT, "Wall_Initial_North_L")
    box_span(cube_mesh, (600.0, 600.0 + WALL_THICK * 0.5, WALL_HEIGHT * 0.5), 800.0, WALL_THICK, WALL_HEIGHT, "Wall_Initial_North_R")

    # 走廊侧墙
    box_span(cube_mesh, (-200.0 - WALL_THICK * 0.5, 800.0, WALL_HEIGHT * 0.5), WALL_THICK, 400.0, WALL_HEIGHT, "Wall_Corridor_West")
    box_span(cube_mesh, (200.0 + WALL_THICK * 0.5, 800.0, WALL_HEIGHT * 0.5), WALL_THICK, 400.0, WALL_HEIGHT, "Wall_Corridor_East")

    # 战斗房间墙
    box_span(cube_mesh, (-1200.0 - WALL_THICK * 0.5, 2100.0, WALL_HEIGHT * 0.5), WALL_THICK, 2200.0, WALL_HEIGHT, "Wall_Battle_West")
    box_span(cube_mesh, (1200.0 + WALL_THICK * 0.5, 2100.0, WALL_HEIGHT * 0.5), WALL_THICK, 2200.0, WALL_HEIGHT, "Wall_Battle_East")
    box_span(cube_mesh, (0.0, 3200.0 + WALL_THICK * 0.5, WALL_HEIGHT * 0.5), 2400.0 + WALL_THICK * 2.0, WALL_THICK, WALL_HEIGHT, "Wall_Battle_North")
    # 南墙留门洞 X∈[-200,200]
    box_span(cube_mesh, (-700.0, 1000.0 - WALL_THICK * 0.5, WALL_HEIGHT * 0.5), 1000.0, WALL_THICK, WALL_HEIGHT, "Wall_Battle_South_L")
    box_span(cube_mesh, (700.0, 1000.0 - WALL_THICK * 0.5, WALL_HEIGHT * 0.5), 1000.0, WALL_THICK, WALL_HEIGHT, "Wall_Battle_South_R")

    # 基础光照
    try:
        dl = spawn(unreal.DirectionalLight, (0.0, 1000.0, 800.0), pitch=-50.0, yaw=-35.0, label="Sun")
        dlc = dl.get_component_by_class(unreal.DirectionalLightComponent)
        dlc.set_mobility(unreal.ComponentMobility.MOVABLE)
        dlc.set_editor_property("intensity", 8.0)
    except Exception as exc:  # noqa: BLE001
        log("directional light setup warning: %s" % exc)

    try:
        spawn(unreal.SkyAtmosphere, (0.0, 0.0, 0.0), label="SkyAtmosphere")
    except Exception as exc:  # noqa: BLE001
        log("sky atmosphere warning: %s" % exc)

    try:
        sl = spawn(unreal.SkyLight, (0.0, 0.0, 500.0), label="SkyLight")
        slc = sl.get_component_by_class(unreal.SkyLightComponent)
        slc.set_mobility(unreal.ComponentMobility.MOVABLE)
        slc.set_editor_property("real_time_capture", True)
    except Exception as exc:  # noqa: BLE001
        log("sky light warning: %s" % exc)

    # 初始房间 4 个出生点（检查点 0 附近）
    for idx, loc in enumerate((
        (0.0, -300.0, 100.0),
        (-250.0, -300.0, 100.0),
        (250.0, -300.0, 100.0),
        (0.0, -450.0, 100.0),
    )):
        spawn(unreal.PlayerStart, loc, label="PlayerStart_%d" % idx)

    saved = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)
    log("save_map -> %s" % saved)
    if not saved:
        raise RuntimeError("save_map failed")


main()
log("DONE")
