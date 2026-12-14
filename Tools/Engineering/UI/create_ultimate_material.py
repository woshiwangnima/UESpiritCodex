"""Author the procedural ultimate skill medallion; no runtime texture dependencies."""
import unreal as ue

folder = '/Game/SpiritCodex/UI/Materials'
name = 'M_UI_UltimateGauge'
if ue.EditorAssetLibrary.does_asset_exist(folder + '/' + name):
    raise RuntimeError('Refusing to replace existing ultimate material')
mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
mat.set_editor_property('material_domain', ue.MaterialDomain.MD_UI)
mat.set_editor_property('blend_mode', ue.BlendMode.BLEND_TRANSLUCENT)
lib = ue.MaterialEditingLibrary
node = lib.create_material_expression(mat, ue.MaterialExpressionCustom, 0, 0)
sources = []
pins = []
for i, key in enumerate(('UV', 'Clock', 'Fill', 'Special', 'Ready')):
    pin = ue.CustomInput()
    pin.set_editor_property('input_name', key)
    pins.append(pin)
    cls = {'UV': ue.MaterialExpressionTextureCoordinate, 'Clock': ue.MaterialExpressionTime}.get(key, ue.MaterialExpressionScalarParameter)
    src = lib.create_material_expression(mat, cls, -400, i*110)
    if cls == ue.MaterialExpressionScalarParameter:
        src.set_editor_property('parameter_name', key)
        src.set_editor_property('default_value', 0)
    sources.append((key, src))
node.set_editor_property('inputs', pins)
node.set_editor_property('output_type', ue.CustomMaterialOutputType.CMOT_FLOAT4)
node.set_editor_property('code', '''
float2 p = 2*UV-1;
float r=length(p), aa=max(fwidth(r),.002), f=saturate(Fill);
float turn=frac(atan2(p.x,-p.y)/6.2831853+1);
float pulse=.5+.5*sin(Clock*3.3);
float3 ink=float3(.012,.021,.033), silver=float3(.24,.30,.34), gold=float3(1,.69,.23);
float3 accent=Special>.5?float3(1,.33,.13):float3(.05,.81,.95);
float3 col=ink*(1.9-.8*r);
float ring=1-smoothstep(.012,.012+aa,abs(r-.836));
float trim=1-smoothstep(.008,.008+aa,abs(r-.905));
col=lerp(col,silver,ring*.7+trim*.65);
if(Special<.5){
 float amp=.075*sin(f*3.14159265);
 float h=lerp(.805,-.805,f);
 float a=h+amp*(sin(5*p.x+1.8*Clock)+.38*sin(11*p.x-.9*Clock));
 float b=h+amp*(.66*sin(6*p.x-1.35*Clock)-.36);
 float clipmask=1-smoothstep(.784,.784+aa,r);
 float back=smoothstep(-aa,aa,p.y-b)*clipmask;
 float front=smoothstep(-aa,aa,p.y-a)*clipmask;
 col=lerp(col,float3(.045,.43,.51),back);
 col=lerp(col,lerp(float3(.014,.19,.36),accent,.52*exp(-3*abs(p.y-a))),front);
 col+=accent*(1-smoothstep(.008,.025+aa,abs(p.y-a)))*clipmask*.65;
 col+=.07*accent*front*pow(.5+.5*sin(11*p.x+5*p.y+Clock*1.6),5);
}else{
 float sector=turn*6;
 float gap=smoothstep(.025,.055,min(frac(sector),1-frac(sector)));
 float arc=(1-smoothstep(.05,.05+aa,abs(r-.72)))*gap;
 float charge=saturate(f*6-floor(sector));
 col=lerp(col,lerp(silver*.27,accent,charge),arc);
 float seam=(1-smoothstep(.013,.013+aa,abs(r-.626)));
 col=lerp(col,lerp(silver*.38,gold,Ready),seam);
}
// A split lance for energy; a hollow four-point seal with satellite facets for special.
float glyph;
if(Special<.5){
 float2 q=float2(p.x+.34*p.y,p.y);
 float lance=abs(q.x)*1.72+abs(q.y+.045)*.46-.205;
 float split=abs(q.x+.012)-.013;
 float wing=abs(abs(q.x)-.166+.37*q.y)*1.35+abs(q.y-.08)*.57-.087;
 glyph=min(max(lance,-split),wing);
}else{
 float diamond=abs(p.x)*1.20+abs(p.y)*.74;
 glyph=max(diamond-.31,.135-diamond);
 glyph=min(glyph,abs(abs(p.x)-.325)+abs(p.y)*.68-.068);
}
float mark=1-smoothstep(-aa,aa,glyph);
float rim=1-smoothstep(.012,.012+aa,abs(r-.858));
float sweep=pow(.5+.5*cos(6.2831853*turn-Clock*1.9),7);
col*=1-.55*(1-smoothstep(.01,.07,glyph));
float3 dim=lerp(float3(.24,.31,.34),float3(.52,.61,.63),f);
col=lerp(col,lerp(dim,float3(1,.91,.69),Ready),mark);
col+=Ready*(gold*rim*(.5+.45*pulse)+accent*(.22+.45*sweep)*exp(-17*max(glyph,0))*mark);
float halo=Ready*(.12+.22*pulse)*exp(-27*abs(r-.918));
float base=1-smoothstep(.916,.916+aa,r);
return float4(lerp(gold,col,base),saturate(base+halo));
''')
for key, src in sources:
    assert lib.connect_material_expressions(src, '', node, key)
for alpha, prop in [(False, ue.MaterialProperty.MP_EMISSIVE_COLOR), (True, ue.MaterialProperty.MP_OPACITY)]:
    mask = lib.create_material_expression(mat, ue.MaterialExpressionComponentMask, 280, 120*int(alpha))
    for ch in 'rgba': mask.set_editor_property(ch, (ch == 'a') == alpha)
    assert lib.connect_material_expressions(node, '', mask, '')
    assert lib.connect_material_property(mask, '', prop)
assert ue.EditorAssetLibrary.save_loaded_asset(mat)
