"""Run once with UnrealEditor-Cmd -run=pythonscript to author the UI material."""
import unreal as ue

folder = '/Game/SpiritCodex/UI/Materials'
name = 'M_UI_CrystalBadge'
if ue.EditorAssetLibrary.does_asset_exist(folder + '/' + name):
    raise RuntimeError('Refusing to overwrite existing crystal badge')
mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
mat.set_editor_property('material_domain', ue.MaterialDomain.MD_UI)
mat.set_editor_property('blend_mode', ue.BlendMode.BLEND_TRANSLUCENT)
lib = ue.MaterialEditingLibrary
node = lib.create_material_expression(mat, ue.MaterialExpressionCustom, 0, 0)
inputs = []
sources = []
for i, (key, default) in enumerate([('UV', None), ('Rank', 0), ('Count', 6), ('Weapon', 0)]):
    pin = ue.CustomInput()
    pin.set_editor_property('input_name', key)
    inputs.append(pin)
    cls = ue.MaterialExpressionTextureCoordinate if default is None else ue.MaterialExpressionScalarParameter
    src = lib.create_material_expression(mat, cls, -400, i * 100)
    if default is not None:
        src.set_editor_property('parameter_name', key)
        src.set_editor_property('default_value', default)
    sources.append((key, src))
node.set_editor_property('inputs', inputs)
node.set_editor_property('output_type', ue.CustomMaterialOutputType.CMOT_FLOAT4)
node.set_editor_property('code', '''
float2 p=(UV-0.5)/0.47;
float n=clamp(round(Count),1,7), r=length(p), aa=max(fwidth(r),0.003);
float4 result=float4(0.15,0.42,0.75,0.09*(1-smoothstep(0.98,1.0,r)));
for(int i=0;i<7;++i){
 if(i>=n)break;
 float a=6.2831853*i/n;
 float2 dir=float2(sin(a),-cos(a));
 float y=dot(p,dir), x=dot(p,float2(-dir.y,dir.x));
 float base=Weapon>0.5?0.16:0.11, shoulder=Weapon>0.5?0.54:0.485;
 float w=Weapon>0.5?min(0.24,0.5*sin(3.14159265/max(n,2.0))):0.28;
 float taper=min((y-base)/(shoulder-base),(1-y)/(1-shoulder));
 float edge=w*taper-abs(x), coverage=saturate(0.5+edge/aa);
 float lit=smoothstep(0.0,1.0,Rank-i);
 float3 col=lerp(float3(0.08,0.11,0.17),float3(0.42,0.79,1.0),lit);
 col*=x<0?1.16:0.67;
 if(Weapon<0.5) col=lerp(col,1,saturate(1-abs(x)/aa)*0.55*lit);
 result=lerp(result,float4(col,1),coverage);
}
float core=Weapon>0.5?r: r*cos(fmod(atan2(p.x,-p.y)+6.806784,1.047198)-0.523599);
float m=saturate(0.5+((Weapon>0.5?0.18:0.234)-core)/aa);
float gleam=saturate(1-length(p+float2(.065,.075))/.095);
return lerp(result,float4(lerp(float3(.34,.64,.86),1,gleam),1),m);
''')
for key, src in sources:
    assert lib.connect_material_expressions(src, '', node, key)
for alpha, prop in [(False, ue.MaterialProperty.MP_EMISSIVE_COLOR), (True, ue.MaterialProperty.MP_OPACITY)]:
    mask = lib.create_material_expression(mat, ue.MaterialExpressionComponentMask, 260, int(alpha)*100)
    for ch in 'rgba': mask.set_editor_property(ch, (ch == 'a') == alpha)
    assert lib.connect_material_expressions(node, '', mask, '')
    assert lib.connect_material_property(mask, '', prop)
# Save the graph without blocking on a renderer; the editor/cooker compiles it on load.
assert ue.EditorAssetLibrary.save_loaded_asset(mat)
