"""Run only against an isolated copy, with SC_GODOT_ROOT set."""
import json
import os
from pathlib import Path
import unreal as u

root = Path(os.environ['SC_GODOT_ROOT']) / 'data/data_assets/exploration/rooms'
index = json.loads((root / 'index.json').read_text('utf8'))
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
for room in ('quiet_lane', 'run_lane'):
    assert levels.load_level('/Game/SpiritCodex/World/Maps/Rooms/L_' + room)
    slot = next(s for s in index['rooms'] if s['room_id'] == room)
    origin = next(m['cell_origin'] for m in index['maps'] if m['map_id'] == slot['map_id'])
    data = json.loads((root / (room + '.json')).read_text('utf8'))
    labels = {a.get_actor_label() for a in actors.get_all_level_actors()}
    for row in data['pickups'] + data['interactables']:
        chest = row['id'] == 'run_reward_chest'
        if not chest and not row['kind'].startswith('coin_'):
            continue
        key = row['id']
        assert key not in labels
        x = origin['x'] + slot['grid']['x'] * index['cell_size']['w'] + row['x'] + row.get('w', 0)/2
        z = -(origin['y'] + slot['grid']['y'] * index['cell_size']['h'] + row['y'] + row.get('h', 0)/2)
        a = actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(x, 0, z))
        a.set_actor_label(key)
        a.set_folder_path('Rewards/' + room)
        a.set_editor_property('tags', ['SCRewardVisual', key])
        c = a.static_mesh_component
        c.set_static_mesh(u.load_asset('/Engine/BasicShapes/' + ('Cube' if chest else 'Cylinder')))
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        if chest:
            a.set_actor_scale3d(u.Vector(.48, .30, .44))
            c.set_material(0, u.load_asset('/Game/SpiritCodex/World/Maps/Prologue/M_Shale'))
        else:
            a.set_actor_rotation(u.Rotator(roll=90), False)
            a.set_actor_scale3d(u.Vector(.24, .24, .055))
        print('Authored', room, key, a.get_actor_location())
    assert levels.save_current_level()
