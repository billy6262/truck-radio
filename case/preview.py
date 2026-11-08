"""Build the case from RadioCase/case_geometry.py without Fusion: STLs, fit checks, renders.

    python case/preview.py            # writes case/stl/*.stl and case/preview/*.png

Needs: manifold3d, trimesh, numpy, matplotlib (pip install manifold3d trimesh matplotlib).
"""
import itertools
import math
import os
import sys

import numpy as np
import trimesh
from manifold3d import CrossSection, Manifold, OpType

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'RadioCase'))
import case_geometry as G  # noqa: E402

SEG = 160


def shape_cs(s):
    k = s[0]
    if k == 'circle':
        _, x, y, d = s
        return CrossSection.circle(d / 2, SEG).translate((x, y))
    if k == 'rect':
        _, x0, y0, x1, y1 = s
        return CrossSection.square((x1 - x0, y1 - y0)).translate((x0, y0))
    if k == 'rrect':  # same decomposition as the Fusion script
        _, cx, cy, w, h, r = s
        hw, hh = w / 2, h / 2
        parts = [shape_cs(('rect', cx - hw, cy - hh + r, cx + hw, cy + hh - r)),
                 shape_cs(('rect', cx - hw + r, cy - hh, cx + hw - r, cy + hh))]
        parts += [shape_cs(('circle', cx + sx * (hw - r), cy + sy * (hh - r), 2 * r))
                  for sx in (-1, 1) for sy in (-1, 1)]
        return CrossSection.batch_boolean(parts, OpType.Add)
    raise ValueError(k)


def build(ops):
    body = None
    for op in ops:
        if op[0] == 'revolve':
            body = CrossSection([op[1]]).revolve(SEG)
            continue
        mode, shapes, z0, z1 = op
        cs = CrossSection.batch_boolean([shape_cs(s) for s in shapes], OpType.Add)
        solid = cs.extrude(z1 - z0).translate((0, 0, z0))
        if mode == 'new':
            body = solid
        elif mode == 'join':
            body = body + solid
        else:
            before = body.volume()
            body = body - solid
            assert body.volume() < before, 'cut removed nothing: %r' % (op,)
    return body


def to_trimesh(m):
    mesh = m.to_mesh()
    return trimesh.Trimesh(np.asarray(mesh.vert_properties)[:, :3], np.asarray(mesh.tri_verts), process=False)


def main():
    out_stl = os.path.join(HERE, 'stl')
    out_png = os.path.join(HERE, 'preview')
    os.makedirs(out_stl, exist_ok=True)
    os.makedirs(out_png, exist_ok=True)

    printed = [(p['name'], p['color'], build(p['ops'])) for p in G.parts()]
    refs = [(p['name'], p['color'], build(p['ops'])) for p in G.references()]

    print('summary:')
    for k, v in G.summary().items():
        print('  %-50s %s' % (k, v))

    # ---- fit checks: no two solids may overlap (the gasket squeeze is intended)
    allowed = {frozenset(('Front gasket (foam or TPU)', 'REF screen glass'))}
    bad = 0
    print('\noverlaps (mm^3):')
    for (na, _, a), (nb, _, b) in itertools.combinations(printed + refs, 2):
        v = (a ^ b).volume()
        if v > 0.01:
            ok = frozenset((na, nb)) in allowed
            bad += not ok
            print('  %-8s %-28s x %-28s %8.2f' % ('ok' if ok else 'CLASH', na, nb, v))
    print('  -> %d unexpected overlaps' % bad)

    # ---- minimum gaps between bought parts and the case
    print('\nclosest approach, reference part -> printed part (mm):')
    for nr, _, r in refs:
        if nr in ('REF dash panel', 'REF welded studs'):
            continue
        best = min(((r.min_gap(p, 10.0), np_) for np_, _, p in printed), key=lambda t: t[0])
        print('  %-26s %5.2f  (%s)' % (nr, best[0], best[1]))

    # STLs are laid out for printing: centred, sitting on z=0, with the print face down.
    flip = {'Housing', 'Bezel'}  # front face on the bed
    print('\nSTLs (print orientation):')
    for name, _, m in printed:
        fn = name.split(' (')[0].lower().replace(' ', '_') + '.stl'
        if name in flip:
            m = m.rotate((180, 0, 0))
        bb = m.bounding_box()
        m = m.translate((-(bb[0] + bb[3]) / 2, -(bb[1] + bb[4]) / 2, -bb[2]))
        to_trimesh(m).export(os.path.join(out_stl, fn))
        bb = m.bounding_box()
        print('  wrote stl/%-28s %5.1f x %5.1f x %5.1f mm' % (fn, bb[3] - bb[0], bb[4] - bb[1], bb[5] - bb[2]))

    render(printed, refs, out_png)


# ----------------------------------------------------------------------------- renders
def section_polys(m, axis, at):
    """Cut a solid with the plane x=at (axis 'x') or y=at (axis 'y'); return 2D polys in (u, z)."""
    if axis == 'x':  # look from the right: u = -y? keep u = y so 'up' stays up after rotation
        mm = m.translate((-at, 0, 0)).rotate((0, 90, 0))   # x->-z, z->x
        cs = mm.slice(0.0)
        return [np.array([(p[1], p[0]) for p in poly]) for poly in cs.to_polygons()]
    mm = m.translate((0, -at, 0)).rotate((-90, 0, 0))
    cs = mm.slice(0.0)
    return [np.array([(p[0], -p[1]) for p in poly]) for poly in cs.to_polygons()]


def render(printed, refs, out_png):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.patches import Polygon
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection

    # --- side section through the middle, and through the screen's top M2 holes
    fig, axes = plt.subplots(1, 2, figsize=(15, 8.5))
    for ax, (axis, at, title) in zip(axes, [('x', 0.0, 'Section through the centre (looking from the right; dash face at z=0)'),
                                            ('x', G.SCREEN_HOLES[1][0], 'Section through the right-hand M2 posts')]):
        for name, col, m in refs + printed:
            if name == 'Dash template':
                continue
            for poly in section_polys(m, axis, at):
                if len(poly) < 3:
                    continue
                # poly columns: (y, z) -> draw z horizontally (front to the right), y up
                ax.add_patch(Polygon(np.c_[poly[:, 1], poly[:, 0]], closed=True, fc=col,
                                     ec='k', lw=0.4, alpha=0.55 if name.startswith('REF') else 0.95))
        ax.set_xlim(G.Z_COVER_OUT - 6, G.BEZEL_H + 6)
        ax.set_ylim(-G.FLANGE / 2 - 8, G.FLANGE / 2 + 8)
        ax.set_aspect('equal')
        ax.set_xlabel('z (mm)   <- into the dash        front ->')
        ax.set_ylabel('y (mm)')
        ax.set_title(title, fontsize=10)
        ax.grid(alpha=0.25)
    handles = [plt.Rectangle((0, 0), 1, 1, fc=c, alpha=0.8) for _, c, _ in printed + refs]
    fig.legend(handles, [n for n, _, _ in printed + refs], loc='lower center', ncol=6, fontsize=8)
    fig.tight_layout(rect=(0, 0.06, 1, 1))
    fig.savefig(os.path.join(out_png, 'section.png'), dpi=110)
    plt.close(fig)

    # --- 3D views: one collection for every triangle so matplotlib depth-sorts per face
    def view3d(fname, items, title, elev, azim, lims):
        light = np.array([-0.45, 0.55, 0.70])
        light /= np.linalg.norm(light)
        tris_all, cols = [], []
        for name, col, m, dz in items:
            tm = to_trimesh(m.translate((0, 0, dz)))
            tris = tm.vertices[tm.faces][:, :, [0, 2, 1]]  # plot axes: (x, z, y) so y is up
            n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
            nn = np.linalg.norm(n, axis=1, keepdims=True)
            n = np.divide(n, nn, out=np.zeros_like(n), where=nn > 0)
            shade = 0.30 + 0.70 * np.abs(n @ light[[0, 2, 1]])
            tris_all.append(tris)
            cols.append(np.clip(np.outer(shade, col), 0, 1))
        fig = plt.figure(figsize=(11, 9))
        ax = fig.add_subplot(111, projection='3d')
        ax.add_collection3d(Poly3DCollection(np.concatenate(tris_all), facecolors=np.concatenate(cols),
                                             linewidths=0))
        (x0, x1), (y0, y1), (z0, z1) = lims
        ax.set_xlim(x0, x1)
        ax.set_ylim(y0, y1)
        ax.set_zlim(z0, z1)
        ax.set_box_aspect((x1 - x0, y1 - y0, z1 - z0))
        ax.view_init(elev=elev, azim=azim)
        ax.set_axis_off()
        ax.set_title(title)
        fig.tight_layout()
        fig.savefig(os.path.join(out_png, fname), dpi=110)
        plt.close(fig)

    P = {n: (c, m) for n, c, m in printed + refs}
    explode = [('Bezel', 80), ('REF dash panel', 55), ('Front gasket (foam or TPU)', 35), ('REF screen glass', 18),
               ('REF screen LCD + board', 18), ('Housing', 0), ('Deck', -50),
               ('REF radio board', -125), ('REF DAC', -125), ('Back cover', -125),
               ('REF Deutsch 4-pin receptacle', -125)]
    items = [(n, P[n][0], P[n][1], dz) for n, dz in explode if n in P and n != 'REF dash panel']
    view3d('exploded.png', items, 'Exploded (front at right): trim bezel, gasket, screen, housing, deck,\n'
           'back cover with radio board, DAC and Deutsch connector', 16, -62, ((-75, 75), (-215, 95), (-62, 62)))
    front = [(n, P[n][0], P[n][1], 0) for n in ('REF dash panel', 'Bezel', 'REF screen glass', 'REF welded studs')]
    view3d('assembled.png', front, 'From the driver side: 75 mm hole, 5 mm trim bezel, glass behind the dash', 14, 140,
           ((-95, 95), (-70, 10), (-70, 70)))
    back = [(n, P[n][0], P[n][1], 0) for n in ('REF dash panel', 'Housing', 'Back cover', 'REF welded studs',
                                                'REF Deutsch 4-pin receptacle')]
    view3d('rear.png', back, 'Behind the dash: stud ears, Deutsch connector and wire hole in the back cover', 18, -35,
           ((-95, 95), (-75, 10), (-70, 70)))
    print('\nwrote preview/section.png, exploded.png, assembled.png, rear.png')


if __name__ == '__main__':
    main()
