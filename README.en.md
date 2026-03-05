# GenDot

GenDot is a Qt Widgets based 2D curve editor for creating and exporting Bezier, B-Spline, and NURBS curve data.

[Chinese version](README.md): `README.md`

## Current Features

- Multi-curve workflow: create curves, multi-select from list, and delete selected curves.
- Curve types: `Bezier`, `B-Spline`, `NURBS`.
- B-Spline knot styles: `Uniform`, `Open Uniform`, `Bezier Compatible`, `Non Uniform`.
- Three working modes:
  - Mode 1 Axis Move: drag the axis origin.
  - Mode 2 Select/Edit: click select, box select, multi-select, drag points/curves, context menu.
  - Mode 3 Draw/Edit: click blank area to add control points and drag points.
- View controls: mouse wheel zoom and canvas panning (`Ctrl + Left Drag` in Select mode).
- Style controls: curve/polygon/point colors, pen styles, show/hide polygon and points.
- Parameter editing:
  - Degree editing for B-Spline/NURBS.
  - Weight editing for NURBS control points.
  - Numeric X/Y editing for active control point.
- Batch convert selected curves to Bezier/B-Spline/NURBS.
- Undo/Redo with `Ctrl+Z` and `Ctrl+Y`.
- Export:
  - Curve data export to JSON (exports all curves when no selection).
  - Curve data import from JSON (append or replace mode).
  - Canvas image export to PNG/JPG/SVG with custom resolution.
  - Optional background toggle (grid/axes) for PNG/JPG/SVG export.
  - Custom export center in world coordinates.

## TODO (Roadmap)

- Batch export (multi-format + multi-resolution)
- Export scope presets (current view / all bounds / selected only)
- Import preview + transform mapping
- View-fit commands and snapping system
- Auto-save and crash recovery
- Unit tests for curve math and I/O compatibility

## Architecture Notes

As features grow, avoid concentrating rendering, interactions, math, and I/O in a single file.

Suggested modular layout:

- `src/ui/`: windows, dialogs, menus, actions
- `src/canvas/`: rendering and interaction controller
- `src/domain/`: curve model and algorithms
- `src/io/`: JSON/SVG/image import-export
- `src/app/`: use-case orchestration and command history

Incremental refactor path:

1. Extract JSON import/export from `curvecanvas.*`
2. Extract rendering to `CanvasRenderer`
3. Move curve math to domain module for testing
4. Centralize menu/action registration

## Quick Start

### 1. Requirements

- CMake 3.16+
- C++17 compiler
- Qt 5/6 Widgets SDK

### 2. Build (Windows / Ninja example)

```powershell
cmake -S . -B build\debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build\debug
```

### 3. Run

The executable is generated in your build directory, usually:

- `build/debug/GenDot.exe` (depends on generator and configuration)

## Usage Notes

- Create curve: choose curve type/style and click `新增曲线`.
- Add control point: switch to Mode 3, left-click on empty canvas.
- Select objects: switch to Mode 2, click or box-select; use `Ctrl` for multi-select.
- Edit point:
  - Drag the active point, or
  - Set exact `X/Y` values in the side panel.
  - For NURBS, edit `weight`.
- Delete:
  - Active point: `Delete` / `Backspace`.
  - Selected curves: `删除选中曲线`.
- Context menu in Mode 2 supports quick style/visibility/convert/delete actions.

## JSON Export Schema

```json
{
  "version": "1.0",
  "curves": [
    {
      "id": "curve-001",
      "name": "Curve 1",
      "type": "NURBS",
      "degree": 3,
      "bsplineStyle": "OpenUniform",
      "controlPoints": [[0.0, 0.0], [1.2, 2.3], [3.0, 1.0]],
      "weights": [1.0, 0.8, 1.1],
      "knots": [0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0],
      "style": {
        "curveColor": "#c82323",
        "polygonColor": "#146ec8",
        "pointColor": "#141414",
        "curvePenStyle": 1,
        "polygonPenStyle": 2
      }
    }
  ]
}
```

`curvePenStyle` and `polygonPenStyle` are integer values from Qt `Qt::PenStyle`.

## Screenshots

No screenshot assets are included yet. Recommended placeholders:

- `doc/images/main-ui.png`
- `doc/images/select-mode.png`
- `doc/images/export-sample.png`

## Known Limitations

- CSV export is not implemented yet.
- Type conversion currently rebuilds parameters and does not guarantee strict geometric equivalence.
- No automated test suite is included yet.

## Project Layout

- `main.cpp`: app entry.
- `mainwindow.*`: UI and side panel interactions.
- `curvecanvas.*`: rendering, curve algorithms, interactions, export, undo/redo state.
- `doc/`: requirement and technical docs.

## Release Checklist

- Build and launch work in a clean environment.
- Interaction sanity check passed: create curve, add point, drag point, box select, multi-select, delete.
- Rendering sanity check passed for Bezier / B-Spline / NURBS.
- Export sanity check passed for JSON and PNG/JPG.
- Undo/Redo sanity check passed on core operations.
- Docs updated: `README.md`, `README.en.md`, and `doc/`.
- Package check passed: no `build/`, temp files, or IDE user files.

## License

See `LICENSE.txt`.
