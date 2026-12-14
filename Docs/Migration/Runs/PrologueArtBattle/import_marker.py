import unreal as u
from pathlib import Path
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert level.load_level('/Game/SpiritCodex/World/Maps/L_Prologue')
p='/Game/SpiritCodex/World/Maps/Prologue/Lookout'
t=u.AssetImportTask(); t.filename=str(root/'T_LookoutShield.png'); t.destination_path=p; t.automated=True; t.save=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t]); tex=u.load_asset(p+'/T_LookoutShield'); assert tex
m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_LookoutShield',p,u.Material,u.MaterialFactoryNew()); m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED); m.set_editor_property('two_sided',True)
lib=u.MaterialEditingLibrary; e=lib.create_material_expression(m,u.MaterialExpressionTextureSample); e.texture=tex
lib.connect_material_property(e,'RGB',u.MaterialProperty.MP_EMISSIVE_COLOR); lib.connect_material_property(e,'A',u.MaterialProperty.MP_OPACITY_MASK); lib.recompile_material(m); assert u.EditorAssetLibrary.save_loaded_asset(m)
a=u.get_editor_subsystem(u.EditorActorSubsystem).spawn_actor_from_class(u.StaticMeshActor,u.Vector(-5530,-30,-610),u.Rotator(90,0,0)); a.set_actor_label('Lookout shield marker'); a.set_actor_scale3d(u.Vector(.72,.72,.72)); c=a.static_mesh_component; c.set_static_mesh(u.load_asset('/Engine/BasicShapes/Plane')); c.set_material(0,m); c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION); assert level.save_current_level()
