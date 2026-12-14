# Run only in a disposable copy with the PythonScriptPlugin enabled.
from pathlib import Path
import re, math, struct, zlib
import unreal as u
root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
base = '/Game/SpiritCodex/World/Maps'
art = base + '/Prologue'
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
assert level.new_level(base + '/L_Prologue', False)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode', u.load_class(None,'/Script/UESpiritCodex.SCAdventureMode'))
# Original looping dusk panorama, sampled in pixel space.
w,h=512,256
rows=bytearray()
for y in range(h):
    rows.append(0)
    for x in range(w):
        a=x*2*math.pi/w
        c=tuple(int(s+(e-s)*min(y/175,1)) for s,e in zip((32,54,91),(248,182,132)))
        if (x-357)**2+(y-83)**2<20**2: c=(255,232,170)
        for n,col in enumerate(((121,132,156),(89,115,134),(47,86,101),(30,66,76))):
            ridge=130+16*n+14*math.sin((2+n)*a+n)+8*math.sin(7*a+n)+4*math.sin(17*a)
            if n==3: ridge-=14*(1-abs((x%13)-6)/6)
            if y>ridge: c=col
        rows.extend(c)
def chunk(k,b): return struct.pack('>I',len(b))+k+b+struct.pack('>I',zlib.crc32(k+b))
src=root/'T_DuskRange.png'; src.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b''))
t=u.AssetImportTask(); t.filename=str(src); t.destination_path=art; t.automated=True; t.save=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t]); tex=u.load_asset(art+'/T_DuskRange')
def material(name, rgb=None):
    m=u.AssetToolsHelpers.get_asset_tools().create_asset(name,art,u.Material,u.MaterialFactoryNew()); m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    lib=u.MaterialEditingLibrary
    if rgb:
        e=lib.create_material_expression(m,u.MaterialExpressionConstant3Vector); e.constant=u.LinearColor(*rgb,1)
    else:
        e=lib.create_material_expression(m,u.MaterialExpressionTextureSample); e.texture=tex
    lib.connect_material_property(e,'',u.MaterialProperty.MP_EMISSIVE_COLOR); lib.recompile_material(m); u.EditorAssetLibrary.save_loaded_asset(m); return m
sky=material('M_DuskRange'); rock=material('M_Shale',(.052,.094,.105)); grass=material('M_Sage',(.29,.52,.32))
cube=u.load_asset('/Engine/BasicShapes/Cube'); V=u.Vector
def block(name,loc,size,mat,folder):
    actor=actors.spawn_actor_from_class(u.StaticMeshActor,V(*loc)); actor.set_actor_label(name); actor.set_folder_path(folder); comp=actor.static_mesh_component; comp.set_static_mesh(cube); comp.set_material(0,mat); comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION); actor.set_actor_scale3d(V(*(s/100 for s in size))); return actor
text=(root/'Source/UESpiritCodex/Private/World/Prologue/SCRoomTable.inl').read_text(encoding='utf8'); rooms={r:int(x) for r,x in re.findall(r'^\{TEXT\("(\w+)"\),(-?\d+),',text,re.M)}
for line in text.splitlines():
    ids=re.findall(r'TEXT\("(\w+)"\)',line)
    if len(ids)<3 or ids[1]!='platforms': continue
    x,y,w,h=map(float,line.rsplit('"),',1)[1].split(',')[:4]); cx=rooms[ids[0]]+x+w/2; folder='Terrain/'+ids[0]; block(ids[2],(cx,0,-y-h/2),(w,64,h),rock,folder); block(ids[2]+'_Rim',(cx,1,-y-2),(w,66,4),grass,folder)
for i in range(12): block('Dusk range %02d'%i,(-9900+1200*i,-160,-540),(1200,4,650),sky,'Scenery')
actors.spawn_actor_from_class(u.PlayerStart,V(-8400,0,-652)); actors.spawn_actor_from_class(u.DirectionalLight,V(-8400,200,0),u.Rotator(0,-45,-90)); assert level.save_current_level()
