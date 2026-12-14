"""One-time split of the legacy L_Prologue host, only in a disposable clone."""
from pathlib import Path
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assert root.name.startswith('SCRoomMaps-'), 'refusing to author in shared editor'
base = '/Game/SpiritCodex/World/Maps'
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assert level.load_level(base + '/L_Prologue')
for room in ('prologue_walk', 'quiet_lane', 'run_lane', 'crouch_lane', 'start_room'):
    terrain = [a for a in actors.get_all_level_actors() if str(a.get_folder_path()) == 'Terrain/' + room]
    assert terrain, room
    package = base + '/Rooms/L_' + room
    assert not u.EditorAssetLibrary.does_asset_exist(package)
    stream = u.EditorLevelUtils.create_new_streaming_level(u.LevelStreamingAlwaysLoaded, package, False)
    assert stream
    u.EditorLevelUtils.make_level_current(stream)
    for old in terrain:
        assert isinstance(old, u.StaticMeshActor)
        new = actors.spawn_actor_from_class(u.StaticMeshActor, old.get_actor_location(), old.get_actor_rotation())
        assert package in new.get_path_name()
        new.set_actor_scale3d(old.get_actor_scale3d())
        new.set_actor_label(old.get_actor_label())
        new.set_folder_path(old.get_folder_path())
        src, dst = old.static_mesh_component, new.static_mesh_component
        dst.set_static_mesh(src.static_mesh)
        for i in range(src.get_num_materials()):
            dst.set_material(i, src.get_material(i))
        dst.set_collision_profile_name("NoCollision")
        dst.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        assert actors.destroy_actor(old)
    u.log('SplitRoom %s %d' % (room, len(terrain)))
assert level.save_all_dirty_levels()
