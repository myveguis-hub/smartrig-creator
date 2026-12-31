"""Small synthetic COLLADA regression test, no third-party assets."""
import pathlib, subprocess, sys, tempfile, xml.etree.ElementTree as ET
EXE = str(pathlib.Path(sys.argv[1]).resolve())
POSE_EXE = str(pathlib.Path(sys.argv[2]).resolve()) if len(sys.argv)>2 else None
I = '1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1'
P = '-0.2 0 0 -0.1 0 0 -0.15 0 0.4 0.1 0 0 0.2 0 0 0.15 0 0.4'
def make(ref):
    skin = f'''<library_controllers><controller id="ctrl"><skin source="#geo"><bind_shape_matrix>{I}</bind_shape_matrix><source id="names"><Name_array id="narray" count="2">mHipRight mHipLeft</Name_array><technique_common><accessor source="#narray" count="2" stride="1"><param name="JOINT" type="Name"/></accessor></technique_common></source><source id="ib"><float_array id="ibarray" count="32">{I} {I}</float_array><technique_common><accessor source="#ibarray" count="2" stride="16"><param name="TRANSFORM" type="float4x4"/></accessor></technique_common></source><source id="weights"><float_array id="warray" count="1">1</float_array><technique_common><accessor source="#warray" count="1" stride="1"><param name="WEIGHT" type="float"/></accessor></technique_common></source><joints><input semantic="JOINT" source="#names"/><input semantic="INV_BIND_MATRIX" source="#ib"/></joints><vertex_weights count="6"><input semantic="JOINT" source="#names" offset="0"/><input semantic="WEIGHT" source="#weights" offset="1"/><vcount>1 1 1 1 1 1</vcount><v>0 0 0 0 0 0 1 0 1 0 1 0</v></vertex_weights></skin></controller></library_controllers>''' if ref else ''
    instance = '<instance_controller url="#ctrl"><skeleton>#mPelvis</skeleton></instance_controller>' if ref else '<instance_geometry url="#geo"/>'
    skeleton = f'<node id="mPelvis" type="JOINT"><matrix>{I}</matrix><node id="mHipRight" type="JOINT"><matrix>{I}</matrix></node><node id="mHipLeft" type="JOINT"><matrix>{I}</matrix></node></node>' if ref else ''
    return f'''<COLLADA version="1.4.1"><asset><unit meter="1"/><up_axis>Z_UP</up_axis></asset><library_geometries><geometry id="geo"><mesh><source id="pos"><float_array id="parray" count="18">{P}</float_array><technique_common><accessor source="#parray" count="6" stride="3"><param name="X" type="float"/><param name="Y" type="float"/><param name="Z" type="float"/></accessor></technique_common></source><source id="uv"><float_array id="uv_array" count="12">0 0 1 0 0.5 1 0 0 1 0 0.5 1</float_array><technique_common><accessor source="#uv_array" count="6" stride="2"><param name="S" type="float"/><param name="T" type="float"/></accessor></technique_common></source><vertices id="vertices"><input semantic="POSITION" source="#pos"/></vertices><triangles count="2"><input semantic="VERTEX" source="#vertices" offset="0"/><input semantic="TEXCOORD" source="#uv" offset="1" set="0"/><p>0 0 1 1 2 2 3 3 4 4 5 5</p></triangles></mesh></geometry></library_geometries>{skin}<library_visual_scenes><visual_scene id="scene">{skeleton}<node id="model"><matrix>{I}</matrix>{instance}</node></visual_scene></library_visual_scenes><scene><instance_visual_scene url="#scene"/></scene></COLLADA>'''
def same(a,b):
    return (a.tag,a.attrib,(a.text or '').strip(),[same(c,d) for c,d in zip(a,b)],len(a))==(b.tag,b.attrib,(b.text or '').strip(),[True]*len(b),len(b))
with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d); ref=d/'ref.dae'; garment=d/'garment.dae'; out=d/'rig.dae'; extra=d/'extra.dae'
    ref.write_text(make(True)); garment.write_text(make(False)); extra.write_text(make(True))
    args=[EXE,str(ref),str(garment),str(out),'legs',str(extra)]
    assert subprocess.run(args).returncode==0
    a=ET.parse(garment);b=ET.parse(out)
    assert same(a.find('library_geometries'),b.find('library_geometries'))
    v=b.find('.//vertex_weights');assert v.get('count')=='6'
    assert list(map(int,v.find('vcount').text.split()))==[1]*6
    vals=list(map(int,v.find('v').text.split()));assert vals[::2]==[0,0,0,1,1,1]
    old=out.read_bytes()
    assert subprocess.run(args).returncode!=0 and out.read_bytes()==old
    extra.write_text(make(True).replace('id="mPelvis"','id="wrong"'))
    bad=d/'bad.dae';args[3]=str(bad)
    assert subprocess.run(args).returncode!=0 and not bad.exists()
    if POSE_EXE:
        pose=d/'pose.txt';pose.write_text(f'1\n2\nmHipLeft {I}\nmHipRight {I}\n')
        p=subprocess.run([POSE_EXE,str(ref),str(garment),str(d/'pose.dae'),str(pose)],capture_output=True,text=True)
        assert p.returncode==0 and 'warnings: 0 -> 0' in p.stdout, p.stdout+p.stderr
    print('Synthetic geometry/UV, isolation, same-skeleton merge, mismatch, overwrite and pose identity checks passed.')
