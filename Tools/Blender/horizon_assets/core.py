"""Shared building blocks for HORIZON's procedural art (Blender 4.2+ / 5.x, runs headless).

Every asset is one mesh object with named material slots. Colours are NOT baked into textures:
  * material slot names ("Bark", "Leaf", ...) are coloured at runtime from game data (Horizon Look palette),
  * vertex colour RGB is a shading multiplier (ambient occlusion, gradients, painterly facet variation),
  * vertex colour alpha is the wind weight for foliage (0 = rigid, 1 = moves most).
Units: metres in Blender, exported as centimetres for Unreal (FBX "units scale").
Convex collision pieces are exported as UCX_<Asset>_NN objects (Unreal custom collision).
"""
from __future__ import annotations

import math
import random
from dataclasses import dataclass, field

import bmesh
import bpy
from mathutils import Matrix, Vector, noise


def translate(x=0.0, y=0.0, z=0.0) -> Matrix:
    return Matrix.Translation((x, y, z))


def rotate(pitch=0.0, yaw=0.0, roll=0.0) -> Matrix:
    """Degrees. Applied as roll (X), then pitch (Y), then yaw (Z)."""
    return (Matrix.Rotation(math.radians(yaw), 4, "Z")
            @ Matrix.Rotation(math.radians(pitch), 4, "Y")
            @ Matrix.Rotation(math.radians(roll), 4, "X"))


def scale(x=1.0, y=None, z=None) -> Matrix:
    y = x if y is None else y
    z = x if z is None else z
    return Matrix.Diagonal((x, y, z, 1.0))


def smoothstep(a: float, b: float, x: float) -> float:
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


@dataclass
class AssetBuilder:
    """Accumulates the geometry of one asset in a single bmesh."""

    name: str
    slots: list[str]
    seed: int = 0
    ao_height: float = 0.6          # metres over which ground contact darkens
    ao_strength: float = 0.35
    facet_jitter: float = 0.07      # per-face brightness variation (hand-painted feel)
    top_light: float = 0.16         # faces looking up get brighter, down darker (painted sky light)
    collision: list[list[Vector]] = field(default_factory=list)

    def __post_init__(self):
        self.bm = bmesh.new()
        self.shade = self.bm.verts.layers.float.new("shade")
        self.wind = self.bm.verts.layers.float.new("wind")
        self.rng = random.Random(self.seed)

    # ------------------------------------------------------------ bookkeeping
    def _finish_part(self, verts, slot, shade, wind, smooth, axis_matrix=None):
        """Assigns slot/shading to freshly created verts. shade=(bottom, top) gradient along part Z."""
        verts = list(verts)
        faces = {f for v in verts for f in v.link_faces}
        index = self.slots.index(slot)
        for f in faces:
            f.material_index = index
            f.smooth = smooth
        if not verts:
            return faces
        inverse = axis_matrix.inverted() if axis_matrix is not None else Matrix.Identity(4)
        local = [(inverse @ v.co).z for v in verts]
        lo, hi = min(local), max(local)
        for v, z in zip(verts, local):
            t = 0.0 if hi - lo < 1e-6 else (z - lo) / (hi - lo)
            v[self.shade] = shade[0] + (shade[1] - shade[0]) * t
            v[self.wind] = wind[0] + (wind[1] - wind[0]) * t if isinstance(wind, tuple) else wind
        return faces

    # ------------------------------------------------------------ primitives
    def cone(self, slot, r_bottom, r_top, height, matrix=Matrix.Identity(4), segments=8,
             shade=(0.8, 1.0), wind=0.0, smooth=False, cap=True):
        """Tapered cylinder standing on its base (z = 0 .. height) in matrix space."""
        m = matrix @ translate(z=height / 2)
        out = bmesh.ops.create_cone(self.bm, cap_ends=cap, cap_tris=False, segments=segments,
                                    radius1=r_bottom, radius2=r_top, depth=height, matrix=m)
        return self._finish_part(out["verts"], slot, shade, wind, smooth, matrix)

    def box(self, slot, sx, sy, sz, matrix=Matrix.Identity(4), shade=(0.85, 1.0), bevel=0.0, wind=0.0):
        """Box standing on its base, centred in X/Y. Optional chamfer catches stylized edge highlights."""
        tmp = bmesh.new()
        bmesh.ops.create_cube(tmp, size=1.0, matrix=matrix @ translate(z=sz / 2) @ scale(sx, sy, sz))
        if bevel > 0:
            bmesh.ops.bevel(tmp, geom=list(tmp.edges) + list(tmp.verts), offset=min(bevel, 0.45 * min(sx, sy, sz)),
                            segments=1, affect="EDGES", profile=0.5, clamp_overlap=True)
        return self._finish_part(self._append(tmp), slot, shade, wind, False, matrix)

    def _append(self, tmp: bmesh.types.BMesh):
        """Joins a temporary bmesh into the asset and returns the new verts."""
        mesh = bpy.data.meshes.new("_tmp")
        tmp.to_mesh(mesh)
        tmp.free()
        self.bm.verts.ensure_lookup_table()
        first = len(self.bm.verts)
        self.bm.from_mesh(mesh)
        bpy.data.meshes.remove(mesh)
        self.bm.verts.ensure_lookup_table()
        return self.bm.verts[first:]

    def blob(self, slot, radius, matrix=Matrix.Identity(4), subdiv=2, roughness=0.18, freq=1.6,
             shade=(0.7, 1.0), wind=0.0, flatten_bottom=None):
        """Noise-displaced icosphere: rocks, foliage clumps, stones."""
        out = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=radius, matrix=Matrix.Identity(4))
        offset = Vector((self.rng.uniform(-50, 50), self.rng.uniform(-50, 50), self.rng.uniform(-50, 50)))
        for v in out["verts"]:
            direction = v.co.normalized()
            n = noise.noise(direction * freq + offset)
            v.co = direction * radius * (1.0 + roughness * n)
            if flatten_bottom is not None:
                v.co.z = max(v.co.z, -radius * flatten_bottom)
            v.co = matrix @ v.co
        return self._finish_part(out["verts"], slot, shade, wind, False, matrix)

    def hull(self, slot, points, matrix=Matrix.Identity(4), shade=(0.8, 1.0), dissolve_deg=7.0, wind=0.0):
        """Convex hull of points: chunky low-poly rocks/foliage with few large planar facets."""
        tmp = bmesh.new()
        verts = [tmp.verts.new(matrix @ Vector(p)) for p in points]
        result = bmesh.ops.convex_hull(tmp, input=verts)
        leftovers = list({g for g in result["geom_interior"] + result["geom_unused"] if isinstance(g, bmesh.types.BMVert)})
        if leftovers:
            bmesh.ops.delete(tmp, geom=leftovers, context="VERTS")
        if dissolve_deg > 0:  # merge almost-coplanar triangles into big facets
            bmesh.ops.dissolve_limit(tmp, angle_limit=math.radians(dissolve_deg), verts=list(tmp.verts), edges=list(tmp.edges))
        bmesh.ops.triangulate(tmp, faces=list(tmp.faces))
        return self._finish_part(self._append(tmp), slot, shade, wind, False, matrix)

    def ellipsoid_points(self, count, sx, sy, sz, min_z=None, roughness=0.18):
        """Random points on a jittered ellipsoid (base at z = 0 when min_z clamps the bottom)."""
        pts = []
        for _ in range(count):
            d = Vector((self.rng.gauss(0, 1), self.rng.gauss(0, 1), self.rng.gauss(0, 1))).normalized()
            r = 1.0 - self.rng.uniform(0, roughness)
            p = Vector((d.x * sx / 2 * r, d.y * sy / 2 * r, d.z * sz / 2 * r + sz / 2))
            if min_z is not None:
                p.z = max(p.z, min_z)
            pts.append(p)
        return pts

    def ribbon(self, slot, spine, widths, matrix=Matrix.Identity(4), up=Vector((0, 0, 1)), fold=0.0,
               serration=0.0, shade=(0.6, 1.0), wind=(0.0, 1.0), double_sided=True, back_shade=0.7):
        """Leaf / blade strip along spine points. fold lifts the midrib (V profile); serration zig-zags edges."""
        verts_left, verts_mid, verts_right = [], [], []
        created = []
        for i, p in enumerate(spine):
            tangent = (spine[min(i + 1, len(spine) - 1)] - spine[max(i - 1, 0)]).normalized()
            side = tangent.cross(up)
            if side.length < 1e-4:
                side = tangent.cross(Vector((1, 0, 0)))
            side.normalize()
            normal = side.cross(tangent).normalized()
            w = widths[i] * (1.0 + (serration if i % 2 else -serration))
            rows = ((verts_left, -side * w), (verts_mid, normal * fold * widths[i]), (verts_right, side * w)) if fold else \
                ((verts_left, -side * w), (verts_right, side * w))
            for target, offset in rows:
                v = self.bm.verts.new(matrix @ (p + offset))
                target.append(v)
                created.append(v)
        # A flat blade (fold == 0) needs no midrib row: half the triangles for dense ground cover.
        strips = ((verts_left, verts_mid), (verts_mid, verts_right)) if fold else ((verts_left, verts_right),)
        backs = set()
        for i in range(len(spine) - 1):
            for a, b in strips:
                quad = [a[i], a[i + 1], b[i + 1], b[i]]
                self.bm.faces.new(quad)
                if double_sided:
                    copies = [self.bm.verts.new(v.co) for v in quad]
                    created.extend(copies)
                    backs.update(copies)
                    self.bm.faces.new(list(reversed(copies)))
        # Shade/wind run along the spine (base → tip), not along Z.
        faces = {f for v in created for f in v.link_faces}
        index = self.slots.index(slot)
        for f in faces:
            f.material_index = index
            f.smooth = False
        base, tip = matrix @ spine[0], matrix @ spine[-1]
        length = max((tip - base).length, 1e-4)
        for v in created:
            t = max(0.0, min(1.0, (v.co - base).dot((tip - base).normalized()) / length))
            v[self.shade] = (shade[0] + (shade[1] - shade[0]) * t) * (back_shade if v in backs else 1.0)
            v[self.wind] = wind[0] + (wind[1] - wind[0]) * t
        return faces

    # ------------------------------------------------------------ collision
    def collision_box(self, sx, sy, sz, matrix=Matrix.Identity(4)):
        corners = [Vector((x * sx / 2, y * sy / 2, z * sz)) for x in (-1, 1) for y in (-1, 1) for z in (0, 1)]
        self.collision.append([matrix @ c for c in corners])

    def collision_cylinder(self, radius, height, matrix=Matrix.Identity(4), segments=8):
        pts = []
        for i in range(segments):
            a = 2 * math.pi * i / segments
            for z in (0.0, height):
                pts.append(matrix @ Vector((math.cos(a) * radius, math.sin(a) * radius, z)))
        self.collision.append(pts)

    # ------------------------------------------------------------ output
    def build(self, preview_colors: dict[str, tuple[float, float, float]]) -> list[bpy.types.Object]:
        bm = self.bm
        bm.normal_update()
        self._write_uvs()
        mesh = bpy.data.meshes.new(self.name)
        bm.to_mesh(mesh)
        self._write_vertex_colors(mesh)
        bm.free()

        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        for slot in self.slots:
            mesh.materials.append(preview_material(slot, preview_colors.get(slot, (0.8, 0.8, 0.8))))

        objects = [obj]
        for i, points in enumerate(self.collision):
            hull = bmesh.new()
            for p in points:
                hull.verts.new(p)
            bmesh.ops.convex_hull(hull, input=hull.verts)
            ucx_mesh = bpy.data.meshes.new(f"UCX_{self.name}_{i:02d}")
            hull.to_mesh(ucx_mesh)
            hull.free()
            ucx = bpy.data.objects.new(ucx_mesh.name, ucx_mesh)
            ucx.display_type = "WIRE"
            bpy.context.scene.collection.objects.link(ucx)
            objects.append(ucx)
        return objects

    def _write_uvs(self):
        """Box projection (1 UV unit = 1 m). Needed by Unreal (lightmap/derived data), not for colour."""
        uv = self.bm.loops.layers.uv.new("UVMap")
        for f in self.bm.faces:
            n = f.normal
            axis = max(range(3), key=lambda k: abs(n[k]))
            for loop in f.loops:
                c = loop.vert.co
                loop[uv].uv = (c.y, c.z) if axis == 0 else (c.x, c.z) if axis == 1 else (c.x, c.y)

    def _write_vertex_colors(self, mesh):
        attribute = mesh.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
        mesh.color_attributes.active_color = attribute
        shade = mesh.attributes["shade"].data
        wind = mesh.attributes["wind"].data
        rng = random.Random(self.seed * 31 + 7)
        for poly in mesh.polygons:
            jitter = (1.0 + rng.uniform(-self.facet_jitter, self.facet_jitter)) * (1.0 + self.top_light * poly.normal.z)
            for li in poly.loop_indices:
                vi = mesh.loops[li].vertex_index
                z = mesh.vertices[vi].co.z
                ao = 1.0 - self.ao_strength * (1.0 - smoothstep(0.0, self.ao_height, z))
                value = max(0.0, min(1.0, shade[vi].value * jitter * ao))
                attribute.data[li].color = (value, value, value, max(0.0, min(1.0, wind[vi].value)))
        mesh.attributes.remove(mesh.attributes["shade"])
        mesh.attributes.remove(mesh.attributes["wind"])


_material_cache: dict[str, bpy.types.Material] = {}


def preview_material(slot: str, rgb, vertex_colors=True) -> bpy.types.Material:
    """Blender-side material: slot colour × vertex colour (matches the in-game M_HorizonStylized)."""
    if slot in _material_cache and _material_cache[slot].name in bpy.data.materials:
        return _material_cache[slot]
    mat = bpy.data.materials.new(slot)
    if hasattr(mat, "use_nodes") and not mat.use_nodes:
        mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    if not vertex_colors:
        bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.75
        _material_cache[slot] = mat
        return mat
    attr = nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Col"
    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1.0
    mix.inputs[6].default_value = (*rgb, 1.0)
    links.new(attr.outputs["Color"], mix.inputs[7])
    links.new(mix.outputs[2], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.85
    _material_cache[slot] = mat
    return mat


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _material_cache.clear()


def export_fbx(path: str, objects: list[bpy.types.Object]):
    for o in bpy.context.scene.objects:
        o.select_set(o in objects)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        object_types={"MESH"},
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",  # 1 m in Blender → 100 cm in Unreal
        mesh_smooth_type="FACE",                # faceted normals (stylized low-poly)
        colors_type="LINEAR",                   # vertex colour bytes = linear multipliers in UE
        use_mesh_modifiers=False,
        add_leaf_bones=False,
        bake_anim=False,
    )
