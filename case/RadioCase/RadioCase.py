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


def run(context):
    ui = None
    try:
        app = adsk.core.Application.get()
        ui = app.userInterface
        importlib.reload(G)  # pick up edits to case_geometry.py without restarting Fusion

        doc = app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
        doc.name = 'Truck Radio dash case'
        design = adsk.fusion.Design.cast(app.activeProduct)
        design.designType = adsk.fusion.DesignTypes.ParametricDesignType
        root = design.rootComponent

        for part in G.parts():
            make_part(design, root, part)

        ref_occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
        ref_occ.component.name = 'Reference parts (not printed)'
        for part in G.references():
            make_part(design, ref_occ.component, part, ref=True)

        app.activeViewport.fit()
        s = G.summary()
        ui.messageBox(
            'Truck Radio case built.\n\n'
            'Depth behind the dash: %.1f mm\nBody: %.0f x %.0f mm, bezel %.0f mm across\n'
            'Spacer ring: %.2f mm thick\n\n'
            'Hide "Reference parts" before exporting. Dimensions: case_geometry.py'
            % (s['depth behind dash back (what must fit in the dash)'], s['body outside'],
               s['body outside'], s['bezel OD'], s['spacer ring thickness']))
    except Exception:
        if ui:
            ui.messageBox('RadioCase failed:\n{}'.format(traceback.format_exc()))
