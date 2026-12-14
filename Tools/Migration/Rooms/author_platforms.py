"""One-shot commandlet for an isolated copy of the five existing room maps."""
import json
import os
from pathlib import Path
import unreal as u

root = Path(os.environ['SC_GODOT_ROOT']) / 'data/data_assets/exploration/rooms'
manifest = json.loads((root / 'index.json').read_text(encoding='utf8'))
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
for room in ('prologue_walk', 'quiet_lane', 'run_lane', 'crouch_lane', 'start_room'):
    assert levels.load_level('/Game/SpiritCodex/World/Maps/Rooms/L_' + room)
    old = {a.get_actor_label(): a for a in actors.get_all_level_actors() if isinstance(a, u.StaticMeshActor)}
    data = json.loads((root / (room + '.json')).read_text(encoding='utf8'))
    slot = next(s for s in manifest['rooms'] if s['room_id'] == room)
    origin = next(m for m in manifest['maps'] if m['map_id'] == slot['map_id'])['cell_origin']
    for index, p in enumerate(data['platforms']):
        key = p.get('id', 'platforms_' + str(index))
        x = origin['x'] + slot['grid']['x'] * manifest['cell_size']['w'] + p['x'] + p['w']/2
        y = origin['y'] + slot['grid']['y'] * manifest['cell_size']['h'] + p['y'] + p['h']/2
        actor = actors.spawn_actor_from_class(u.SCPlatform, u.Vector(x, 0, -y))
        actor.set_editor_property('room_id', room)
        actor.set_editor_property('platform_id', key)
        actor.get_editor_property('geometry').set_box_extent(u.Vector(p['w']/2, 32, p['h']/2))
        behavior = actor.get_editor_property('behavior')
        behavior.set_editor_property('one_way', p['type'] == 'one_way')
        behavior.set_editor_property('collapse_delay', p.get('collapse_delay', 0))
        behavior.set_editor_property('belt_speed', p.get('belt_speed', 0))
        for prop, suffix in [('body', ''), ('rim', '_Rim')]:
            previous = old.pop(key + suffix)
            source = previous.static_mesh_component
            dest = actor.get_editor_property(prop)
            dest.set_static_mesh(source.static_mesh)
            for i in range(source.get_num_materials()):
                dest.set_material(i, source.get_material(i))
            dest.set_world_transform(source.get_world_transform(), False, True)
            assert actors.destroy_actor(previous)
        actor.set_actor_label(key)
        actor.set_folder_path('Terrain/' + room)
    assert not old
    assert levels.save_current_level()
