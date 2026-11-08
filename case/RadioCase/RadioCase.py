# Fusion 360 script: builds the Truck Radio dash case as native, editable bodies.
#
# Run: Utilities > Add-Ins > Scripts and Add-Ins > Scripts > RadioCase > Run
#      (or "+" > pick this folder, if it is not listed yet).
# Every dimension lives in case_geometry.py next to this file. Change a number there and
# run the script again: it opens a fresh design each time, so nothing gets overwritten.
#
# Components: one per printed part, plus "Reference parts" (screen, boards, dash) for checking
# fits. Right-click a body > Save As Mesh (or File > 3D Print) to get an STL.
import importlib
import os
import sys
import traceback

import adsk.core
import adsk.fusion

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import case_geometry as G  # noqa: E402

CM = 0.1  # Fusion's API works in cm


class Builder:
    def __init__(self, comp):
        self.comp = comp
        self.planes = {}
        self.body = None

    def plane(self, z):
        z = round(z, 4)
        if abs(z) < 1e-9:
            return self.comp.xYConstructionPlane
        if z not in self.planes:
            pin = self.comp.constructionPlanes.createInput()
            pin.setByOffset(self.comp.xYConstructionPlane, adsk.core.ValueInput.createByReal(z * CM))
            pl = self.comp.constructionPlanes.add(pin)
            pl.isLightBulbOn = False
            self.planes[z] = pl
        return self.planes[z]

    @staticmethod
    def _pt(sketch, x, y, z):
        return sketch.modelToSketchSpace(adsk.core.Point3D.create(x * CM, y * CM, z * CM))

    def _draw(self, sketch, shape, z):
        circles = sketch.sketchCurves.sketchCircles
        lines = sketch.sketchCurves.sketchLines
        kind = shape[0]
        if kind == 'circle':
            _, x, y, d = shape
            circles.addByCenterRadius(self._pt(sketch, x, y, z), d / 2 * CM)
        elif kind == 'rect':
            _, x0, y0, x1, y1 = shape
            lines.addTwoPointRectangle(self._pt(sketch, x0, y0, z), self._pt(sketch, x1, y1, z))
        elif kind == 'rrect':
            # union of a cross of two rectangles and four corner circles (profiles are unioned)
            _, cx, cy, w, h, r = shape
            hw, hh = w / 2, h / 2
            self._draw(sketch, ('rect', cx - hw, cy - hh + r, cx + hw, cy + hh - r), z)
            self._draw(sketch, ('rect', cx - hw + r, cy - hh, cx + hw - r, cy + hh), z)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    self._draw(sketch, ('circle', cx + sx * (hw - r), cy + sy * (hh - r), 2 * r), z)
        else:
            raise ValueError('unknown shape ' + kind)

    def prism(self, mode, shapes, z0, z1, label):
        sk = self.comp.sketches.add(self.plane(z0))
        sk.name = label
        sk.isComputeDeferred = True
        for s in shapes:
            self._draw(sk, s, z0)
        sk.isComputeDeferred = False
        profs = adsk.core.ObjectCollection.create()
        for p in sk.profiles:
            profs.add(p)
        op = {'new': adsk.fusion.FeatureOperations.NewBodyFeatureOperation,
              'join': adsk.fusion.FeatureOperations.JoinFeatureOperation,
              'cut': adsk.fusion.FeatureOperations.CutFeatureOperation}[mode]
        ext = self.comp.features.extrudeFeatures
        inp = ext.createInput(profs, op)
        inp.setOneSideExtent(
            adsk.fusion.DistanceExtentDefinition.create(adsk.core.ValueInput.createByReal((z1 - z0) * CM)),
            adsk.fusion.ExtentDirections.PositiveExtentDirection)
        if mode != 'new':
            inp.participantBodies = [self.body]
        feat = ext.add(inp)
        feat.name = label
        sk.isVisible = False
        if mode == 'new':
            self.body = feat.bodies.item(0)

    def revolve(self, outline, label):
        sk = self.comp.sketches.add(self.comp.xZConstructionPlane)
        sk.name = label
        lines = sk.sketchCurves.sketchLines
        pts = [self._pt(sk, r, 0.0, z) for r, z in outline]
        first = lines.addByTwoPoints(pts[0], pts[1])
        prev = first
        for p in pts[2:]:
            prev = lines.addByTwoPoints(prev.endSketchPoint, p)
        lines.addByTwoPoints(prev.endSketchPoint, first.startSketchPoint)
        prof = sk.profiles.item(0)
        rev = self.comp.features.revolveFeatures
        inp = rev.createInput(prof, self.comp.zConstructionAxis,
                              adsk.fusion.FeatureOperations.NewBodyFeatureOperation)
        inp.setAngleExtent(False, adsk.core.ValueInput.createByString('360 deg'))
        feat = rev.add(inp)
        feat.name = label
        sk.isVisible = False
        self.body = feat.bodies.item(0)

    def run(self, ops):
        for i, op in enumerate(ops):
            label = '%s %d' % (op[0], i + 1)
            if op[0] == 'revolve':
                self.revolve(op[1], label)
            else:
                mode, shapes, z0, z1 = op
                self.prism(mode, shapes, z0, z1, label)
        return self.body


def make_part(design, parent, part, ref=False):
    occ = parent.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    comp = occ.component
    comp.name = part['name']
    body = Builder(comp).run(part['ops'])
    body.name = part['name']
    try:  # cosmetic only; never let an appearance problem stop the build
        r, g, b = [int(255 * c) for c in part['color']]
        appear = design.appearances.itemByName('RadioCase ' + part['name'])
        if appear is None:
            lib = adsk.core.Application.get().materialLibraries.itemByName('Fusion 360 Appearance Library') \
                or adsk.core.Application.get().materialLibraries.itemByName('Fusion Appearance Library')
            base = lib.appearances.itemByName('Plastic - Matte (Yellow)')
            appear = design.appearances.addByCopy(base, 'RadioCase ' + part['name'])
            for k in range(appear.appearanceProperties.count):
                prop = appear.appearanceProperties.item(k)
                if isinstance(prop, adsk.core.ColorProperty) and prop.value:
                    prop.value = adsk.core.Color.create(r, g, b, 255)
        body.appearance = appear
        if ref:
            body.opacity = 0.45
    except Exception:
        pass
    return occ


PROJECT = 'Truck Radio'
DESIGN_NAME = 'Truck Radio dash case'
OUT_DIR = os.path.join(os.path.dirname(HERE), 'fusion')  # case/fusion: .f3d, .step, views, log


def find_or_create_project(app, name):
    projects = app.data.dataProjects
    for i in range(projects.count):
        if projects.item(i).name == name:
            return projects.item(i)
    return projects.add(name)


def free_name(folder, base):
    taken = {folder.dataFiles.item(i).name for i in range(folder.dataFiles.count)}
    if base not in taken:
        return base
    n = 2
    while '%s v%d' % (base, n) in taken:
        n += 1
    return '%s v%d' % (base, n)


def save_view(app, orientation, path):
    vp = app.activeViewport
    cam = vp.camera
    cam.viewOrientation = orientation
    cam.isSmoothTransition = False
    cam.isFitView = True
    vp.camera = cam
    adsk.doEvents()  # let the camera move land before grabbing the frame
    vp.refresh()
    vp.saveAsImageFile(path, 1600, 1200)


def run(context):
    # context {'quiet': True} (from the run-once start-up add-in) skips the message boxes, so an
    # unattended run never sits waiting for a click; run_log.txt has the result either way.
    quiet = isinstance(context, dict) and context.get('quiet')
    ui = None
    log = []
    msg = None
    try:
        app = adsk.core.Application.get()
        ui = app.userInterface
        importlib.reload(G)  # pick up edits to case_geometry.py without restarting Fusion
        os.makedirs(OUT_DIR, exist_ok=True)

        doc = app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
        design = adsk.fusion.Design.cast(app.activeProduct)
        design.designType = adsk.fusion.DesignTypes.ParametricDesignType
        root = design.rootComponent  # its name follows the document name; it can't be set

        printed = []
        for part in G.parts():
            printed.append(make_part(design, root, part))
            log.append('built  %s' % part['name'])

        ref_occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
        ref_occ.component.name = 'Reference parts (not printed)'
        for part in G.references():
            make_part(design, ref_occ.component, part, ref=True)
            log.append('built  %s' % part['name'])

        # pictures for checking, then the local exports
        V = adsk.core.ViewOrientations
        save_view(app, V.IsoTopRightViewOrientation, os.path.join(OUT_DIR, 'view_iso_front.png'))
        save_view(app, V.IsoBottomLeftViewOrientation, os.path.join(OUT_DIR, 'view_iso_back.png'))
        save_view(app, V.RightViewOrientation, os.path.join(OUT_DIR, 'view_side.png'))
        save_view(app, V.IsoTopRightViewOrientation, os.path.join(OUT_DIR, 'view_iso_front.png'))
        log.append('saved  view images')

        em = design.exportManager
        f3d = os.path.join(OUT_DIR, DESIGN_NAME + '.f3d')
        em.execute(em.createFusionArchiveExportOptions(f3d))
        step = os.path.join(OUT_DIR, DESIGN_NAME + '.step')
        em.execute(em.createSTEPExportOptions(step))
        log.append('export %s\nexport %s' % (f3d, step))

        # save into the Fusion project (cloud) so it shows up in the Data Panel
        saved = '(not saved)'
        try:
            project = find_or_create_project(app, PROJECT)
            name = free_name(project.rootFolder, DESIGN_NAME)
            doc.saveAs(name, project.rootFolder, 'Generated by case/RadioCase/RadioCase.py', '')
            saved = '%s / %s' % (PROJECT, name)
            log.append('saved  to project ' + saved)
        except Exception:
            log.append('SAVE FAILED\n' + traceback.format_exc())

        s = G.summary()
        log.append('OK')
        msg = ('Truck Radio case built and saved to "%s".\n\n'
               'Behind the dash: %.0f x %.0f mm box, %.1f mm deep; studs %.0f mm apart\n'
               'Bezel: %s\n\nAlso exported to %s (.f3d, .step).\nDimensions: case_geometry.py'
               % (saved, s['box outside'], s['box outside'], s['depth behind dash back'],
                  s['stud spacing'], s['bezel'], OUT_DIR))
    except Exception:
        log.append('FAILED\n' + traceback.format_exc())
        msg = 'RadioCase failed:\n' + traceback.format_exc()
    try:
        with open(os.path.join(OUT_DIR, 'run_log.txt'), 'w') as f:
            f.write('\n'.join(log) + '\n')
    except Exception:
        pass
    if ui and msg and not quiet:
        ui.messageBox(msg)
