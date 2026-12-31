"""Vaskikas, the brassworks: materials and shapes. One unit is 100 px of the 1840 x 880 design; x to the right, z up (0 at the top edge), y into the picture."""
import bpy, math, random
from mathutils import noise, Vector
R = random.Random(4)

def rgb(h): 
    h = h.lstrip('#'); v = [int(h[i:i+2], 16) / 255 for i in (0, 2, 4)]
    return tuple((c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4) for c in v) + (1,)

def material(name, dark, mid, light, rough=(.5, .8), metal=0, scale=(1, 1, 1), noise_scale=2.0, bump=.3, edge=None, edge_amt=.6, dirt=.7, seedy=True, fine=0.0):
    """Painted planes: three tones by large noise, worn light on edges, dirt in corners."""
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; N = t.nodes; L = t.links; b = N['Principled BSDF']
    co = N.new('ShaderNodeTexCoord'); mp = N.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value = scale; L.new(co.outputs['Object'], mp.inputs['Vector'])
    if seedy:
        inf = N.new('ShaderNodeObjectInfo'); mul = N.new('ShaderNodeVectorMath'); mul.operation = 'SCALE'; cmb = N.new('ShaderNodeCombineXYZ')
        for i in range(3): L.new(inf.outputs['Random'], cmb.inputs[i])
        L.new(cmb.outputs[0], mul.inputs[0]); mul.inputs['Scale'].default_value = 40; L.new(mul.outputs[0], mp.inputs['Location'])
    n = N.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = noise_scale; n.inputs['Detail'].default_value = 5; n.inputs['Roughness'].default_value = .62; n.inputs['Distortion'].default_value = .5; L.new(mp.outputs[0], n.inputs['Vector'])
    r = N.new('ShaderNodeValToRGB'); e = r.color_ramp.elements; e[0].position = .32; e[0].color = rgb(dark); e[1].position = .68; e[1].color = rgb(light); k = e.new(.5); k.color = rgb(mid); L.new(n.outputs['Fac'], r.inputs['Fac'])
    col = r.outputs['Color']
    if seedy:                                    # each piece its own tone
        hs = N.new('ShaderNodeHueSaturation'); mr = N.new('ShaderNodeMapRange'); mr.inputs['To Min'].default_value = .62; mr.inputs['To Max'].default_value = 1.3; L.new(inf.outputs['Random'], mr.inputs['Value']); L.new(mr.outputs[0], hs.inputs['Value']); L.new(col, hs.inputs['Color']); col = hs.outputs['Color']
    ao = N.new('ShaderNodeAmbientOcclusion'); ao.inputs['Distance'].default_value = .22; ao.samples = 6
    mix = N.new('ShaderNodeMix'); mix.data_type = 'RGBA'; mix.blend_type = 'MULTIPLY'; mix.inputs['Factor'].default_value = dirt; L.new(col, mix.inputs['A']); L.new(ao.outputs['Color'], mix.inputs['B']); col = mix.outputs['Result']
    if edge:
        g = N.new('ShaderNodeNewGeometry'); er = N.new('ShaderNodeValToRGB'); er.color_ramp.elements[0].position = .52; er.color_ramp.elements[1].position = .6; L.new(g.outputs['Pointiness'], er.inputs['Fac'])
        ma = N.new('ShaderNodeMath'); ma.operation = 'MULTIPLY'; ma.inputs[1].default_value = edge_amt; L.new(er.outputs['Color'], ma.inputs[0])
        m2 = N.new('ShaderNodeMix'); m2.data_type = 'RGBA'; L.new(ma.outputs[0], m2.inputs['Factor']); L.new(col, m2.inputs['A']); m2.inputs['B'].default_value = rgb(edge); col = m2.outputs['Result']
    L.new(col, b.inputs['Base Color']); b.inputs['Metallic'].default_value = metal
    rr = N.new('ShaderNodeMapRange'); rr.inputs['To Min'].default_value = rough[1]; rr.inputs['To Max'].default_value = rough[0]; L.new(n.outputs['Fac'], rr.inputs['Value']); L.new(rr.outputs[0], b.inputs['Roughness'])
    bp = N.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = bump; bp.inputs['Distance'].default_value = .06; L.new(n.outputs['Fac'], bp.inputs['Height']); L.new(bp.outputs[0], b.inputs['Normal'])
    return m

def glow(name, color, strength):
    m = bpy.data.materials.new(name); m.use_nodes = True; N = m.node_tree.nodes; N.clear(); e = N.new('ShaderNodeEmission'); e.inputs[0].default_value = rgb(color); e.inputs[1].default_value = strength; o = N.new('ShaderNodeOutputMaterial'); m.node_tree.links.new(e.outputs[0], o.inputs[0]); return m

def embers(name, heat):
    """Coal that burns: dark crust, the fire in its cracks."""
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; N = t.nodes; L = t.links; b = N['Principled BSDF']; b.inputs['Base Color'].default_value = rgb('#0b0807'); b.inputs['Roughness'].default_value = .9
    co = N.new('ShaderNodeTexCoord'); n = N.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = 11; n.inputs['Detail'].default_value = 4; L.new(co.outputs['Object'], n.inputs['Vector'])
    r = N.new('ShaderNodeValToRGB'); e = r.color_ramp.elements; e[0].position = .44; e[0].color = (0, 0, 0, 1); e[1].position = .74; e[1].color = (1, .24, .012, 1); k = e.new(.56); k.color = (.7, .04, .001, 1); L.new(n.outputs['Fac'], r.inputs['Fac'])
    L.new(r.outputs['Color'], b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = heat; return m

def mats():
    M = {}
    M['oak']   = material('oak', '#23140a', '#37200f', '#52331b', (.5, .85), 0, (.22, 4, 4), 2.6, 0.56, '#a5733f', 0.38)
    M['oakv']  = material('oakv', '#23130a', '#351e0e', '#4d301a', (.5, .85), 0, (4, 4, .22), 2.6, 0.56, '#a5733f', 0.38)
    M['drawer']= material('drawer', '#1e110a', '#2c190d', '#3d2514', (.45, .75), 0, (.2, 4, 4), 2.4, 0.43, '#8e6034', 0.38)
    M['iron']  = material('iron', '#0d0c0c', '#1d1b1a', '#34302d', (.35, .7), .8, (1, 1, 1), 5, .5, '#8b8179', .6)
    M['brass'] = material('brass', '#9a6728', '#bd8434', '#d8a34f', (.28, .5), 1, (1, 1, 1), 2.4, 0.10, '#ffe2a0', 0.45, .85)
    M['copper']= material('copper', '#4d2011', '#93472a', '#c8764a', (.22, .5), 1, (1, 1, 1), 2.0, .3, '#f4b68c', .6, .85)
    M['brick'] = material('brick', '#3a1a10', '#5b2a1a', '#733c24', (.75, .95), 0, (1, 1, 1), 3, 0.37, '#a5694a', 0.26, .85)
    M['stone'] = material('stone', '#1c1815', '#38302a', '#544940', (.7, .95), 0, (1, 1, 1), 1.6, .6, '#7d7064', .35)
    M['mortar']= material('mortar', '#14100d', '#241c17', '#342a22', (.9, 1), 0, (1, 1, 1), 4, .5, seedy=False)
    M['slate'] = material('slate', '#0d0b0b', '#141110', '#1c1816', (.6, .85), 0, (1, 1, 1), 1.2, .2, seedy=False)
    M['coal']  = material('coal', '#050404', '#0c0a09', '#1a1512', (.4, .8), 0, (1, 1, 1), 6, .8)
    M['leather']= material('leather', '#1f100a', '#3b1f12', '#5a3420', (.5, .8), 0, (1, 1, 1), 5, .4)
    return M

def link(o, mat=None):
    bpy.context.scene.collection.objects.link(o)
    if mat: o.data.materials.append(mat)
    return o

def mesh(name, v, f, mat=None, smooth=False):
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f); me.update()
    if smooth:
        for p in me.polygons: p.use_smooth = True
    return link(bpy.data.objects.new(name, me), mat)

def bevel(o, w, seg=2):
    b = o.modifiers.new('b', 'BEVEL'); b.width = w; b.segments = seg; b.limit_method = 'ANGLE'; return o

def slab(x0, x1, z0, z1, y0, y1, mat, bev=.03, rough=.02, cut=.45, seed=None):
    """A hewn block: a box in pieces whose points wander, so that no edge is straight."""
    s = Vector((R.uniform(0, 99), R.uniform(0, 99), R.uniform(0, 99)))
    nx, nz, ny = (max(1, int(abs(b - a) / cut)) for a, b in ((x0, x1), (z0, z1), (y0, y1)))
    nx, nz, ny = min(nx, 60), min(nz, 24), min(ny, 8)
    v, idx, f = [], {}, []
    def P(i, j, k):
        if (i, j, k) not in idx:
            p = Vector((x0 + (x1 - x0) * i / nx, y0 + (y1 - y0) * k / ny, z0 + (z1 - z0) * j / nz)); d = noise.noise_vector(p * 1.1 + s) * rough + noise.noise_vector(p * 3.7 + s) * rough * .4
            idx[i, j, k] = len(v); v.append(p + d)
        return idx[i, j, k]
    for i in range(nx):
        for j in range(nz):
            for k, o in ((0, 1), (ny, -1)): q = [P(i, j, k), P(i + 1, j, k), P(i + 1, j + 1, k), P(i, j + 1, k)]; f.append(q[::o])
    for i in range(nx):
        for k in range(ny):
            for j, o in ((0, -1), (nz, 1)): q = [P(i, j, k), P(i + 1, j, k), P(i + 1, j, k + 1), P(i, j, k + 1)]; f.append(q[::o])
    for j in range(nz):
        for k in range(ny):
            for i, o in ((0, 1), (nx, -1)): q = [P(i, j, k), P(i, j + 1, k), P(i, j + 1, k + 1), P(i, j, k + 1)]; f.append(q[::-o])
    return bevel(mesh('slab', v, f, mat), bev)

def turned(profile, mat, at=(0, 0, 0), axis='y', seg=48, dent=0.0, scale=1, tilt=(0, 0, 0)):
    """Turned on a lathe: (radius, along) points round an axis. Dents make each one its own."""
    s = R.uniform(0, 99); v, f = [], []; n = len(profile)
    for i in range(seg):
        a = 2 * math.pi * i / seg
        for r, h in profile:
            k = 1 + dent * noise.noise(Vector((math.cos(a) * 1.5 + s, math.sin(a) * 1.5, h * 4)))
            c, d = r * k * math.cos(a), r * k * math.sin(a); v.append((c, h, d) if axis == 'y' else (c, d, h) if axis == 'z' else (h, c, d))
    for i in range(seg):
        for j in range(n - 1):
            a, b = i * n + j, ((i + 1) % seg) * n + j; f.append((a, b, b + 1, a + 1))
    o = mesh('turned', v, f, mat, True); o.location = at; o.scale = (scale,) * 3; o.rotation_euler = tilt
    es = o.modifiers.new('e', 'EDGE_SPLIT'); es.split_angle = math.radians(38); return o

def rivet(x, z, y, mat, r=.045):
    return turned([(r * 1.15, 0), (r * 1.1, -r * .25), (r * .85, -r * .6), (r * .45, -r * .82), (0.0001, -r * .9)], mat, (x, y, z), seg=14, dent=.12)

def tube(points, radius, mat, taper=None, res=6, cyclic=False):
    c = bpy.data.curves.new('tube', 'CURVE'); c.dimensions = '3D'; c.bevel_depth = radius; c.bevel_resolution = res; c.resolution_u = 16; c.use_fill_caps = True
    s = c.splines.new('NURBS'); s.points.add(len(points) - 1); s.order_u = 4; s.use_endpoint_u = not cyclic; s.use_cyclic_u = cyclic
    for i, p in enumerate(points): s.points[i].co = (*p, 1); s.points[i].radius = taper[i] if taper else 1
    return link(bpy.data.objects.new('tube', c), mat)

def light(kind, at, color, power, size=.5, aim=None, size_y=None, spot=None):
    d = bpy.data.lights.new('l', kind); d.energy = power; d.color = rgb(color)[:3]; o = bpy.data.objects.new('l', d); o.location = at
    if kind == 'AREA':
        d.size = size
        if size_y: d.shape = 'RECTANGLE'; d.size_y = size_y
    elif kind != 'SUN': d.shadow_soft_size = size
    if spot: d.spot_size = math.radians(spot); d.spot_blend = .8
    if aim: o.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.scene.collection.objects.link(o); return o
