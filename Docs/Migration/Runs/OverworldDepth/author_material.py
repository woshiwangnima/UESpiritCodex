"""Run with UnrealEditor-Cmd -run=pythonscript in the disposable build."""
from pathlib import Path
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
assert root.name == 'SCDepthValidation'
folder = '/Game/SpiritCodex/World/Backdrop'
a = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary
m = a.create_asset('M_LaneDepth', folder, u.Material, u.MaterialFactoryNew())
m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided', True)
c = lib.create_material_expression(m, u.MaterialExpressionCustom)
names = ['Sky', 'Middle', 'Near', 'UV', 'Pos', 'Eye', 'Clock']
inputs = []
for name in names:
    item = u.CustomInput()
    item.set_editor_property('input_name', name)
    inputs.append(item)
c.set_editor_property('inputs', inputs)
c.set_editor_property('code', '''
float width = 960.;
float height = width * View.ViewSizeAndInvSize.y / View.ViewSizeAndInvSize.x;
float left = Eye.x - width * .5;
float x = UV.x * width;
float y = UV.y * height;
float v = clamp(-Eye.z - 720., -96., 96.);
float3 sky = Texture2DSample(Sky,SkySampler,float2((x+left*.10)/768.,saturate((y+48.-v*.12)/(height+96.)))).rgb;
float4 mid = Texture2DSample(Middle,MiddleSampler,float2((x+left*.32)/768.,saturate((y+48.-v*.26)/(height+96.))));
float spacing = max(384.,width*.25);
float phase = (x+left*.62)/spacing;
float angle = .018*(.75*sin(Clock*.85)+.25*sin(Clock*2.55))*cos(floor(phase)*1.7);
float2 p = float2((frac(phase)-.5)*spacing,y+8.-v*.42);
float2 uv = float2(dot(p,float2(cos(angle),sin(angle)))/spacing+.5,dot(p,float2(-sin(angle),cos(angle)))/height);
float4 nearArt = Texture2DSample(Near,NearSampler,saturate(uv));
return lerp(lerp(sky,mid.rgb,mid.a),nearArt.rgb,nearArt.a*all(uv>=0)*all(uv<=1));
''')
for name, filename in zip(names, ['sky','lane_middle','lane_near']):
    t = u.AssetImportTask(); t.filename = str(root/(filename+'.png')); t.destination_path = folder
    t.destination_name = 'T_'+filename; t.automated = True; t.save = True
    a.import_asset_tasks([t]); e = lib.create_material_expression(m,u.MaterialExpressionTextureObject)
    e.set_editor_property('texture', u.load_asset(folder+'/'+t.destination_name))
    assert lib.connect_material_expressions(e,'',c,name)
for name, cls, pin in [('UV',u.MaterialExpressionScreenPosition,'ViewportUV'),('Pos',u.MaterialExpressionWorldPosition,''),('Eye',u.MaterialExpressionCameraPositionWS,''),('Clock',u.MaterialExpressionTime,'')]:
    assert lib.connect_material_expressions(lib.create_material_expression(m, cls),pin,c,name)
assert lib.connect_material_property(c,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m)
