# GenDot

GenDot 是一个基于 Qt Widgets 的 2D 曲线编辑与数据导出工具，支持 Bezier、B-Spline、NURBS 三类曲线的交互式编辑。

English version: `README.en.md`

## 当前能力

- 多曲线管理：新增曲线、列表多选、删除选中曲线。
- 三种曲线类型：`Bezier`、`B-Spline`、`NURBS`。
- B-Spline 节点风格：`Uniform`、`Open Uniform`、`Bezier Compatible`、`Non Uniform`。
- 3 种工作模式：
  - 模式1 坐标轴移动：拖拽平移坐标原点。
  - 模式2 选择编辑：点选/框选/多选、拖拽点、拖拽整条曲线、右键菜单。
  - 模式3 绘图编辑：点击空白添加控制点，拖拽控制点。
- 视图交互：滚轮缩放、选择模式下 `Ctrl + 左键拖拽` 平移画布。
- 样式编辑：曲线/控制多边形/控制点颜色，曲线与控制多边形线型，显示隐藏控制点与控制多边形。
- 参数编辑：
  - B-Spline/NURBS 阶数编辑。
  - NURBS 控制点权重编辑。
  - 控制点坐标数值编辑。
- 曲线转换：将选中曲线统一转换为目标类型（Bezier、B-Spline、NURBS）。
- 撤回/重做：支持 `Ctrl+Z` 与 `Ctrl+Y`。
- 导出：
  - 曲线数据导出为 JSON。
  - 画布导出为 PNG/JPG（可指定分辨率）。

## 快速开始

### 1. 环境要求

- CMake 3.16+
- C++17 编译器
- Qt 5/6 Widgets 开发环境

### 2. 构建（Windows / Ninja 示例）

```powershell
cmake -S . -B build\debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build\debug
```

### 3. 运行

可执行文件位于构建目录中，通常为：

- `build/debug/GenDot.exe`（取决于生成器与配置）

## 界面截图

当前仓库未包含截图资源，建议在 `doc/images/` 下补充后替换以下占位：

- 主界面：`doc/images/main-ui.png`
- 选择编辑模式：`doc/images/select-mode.png`
- 导出结果示例：`doc/images/export-sample.png`

## 操作说明

- 新建曲线：左侧 `新建曲线` 区域选择类型与样式后，点击 `新增曲线`。
- 添加控制点：切到模式3，在画布空白处左键点击。
- 选择对象：切到模式2，左键点选，`Ctrl` 辅助多选，拖拽框选批量选择。
- 编辑控制点：
  - 鼠标拖拽活动点，或在右侧输入 `X/Y` 数值。
  - NURBS 可调 `权重`。
- 删除：
  - 删除当前点：`Delete`/`Backspace` 或按钮。
  - 删除曲线：`删除选中曲线`。
- 右键菜单（模式2）：
  - 点/曲线快捷编辑颜色、显示状态、转换、删除。
- 缩放和平移：
  - 滚轮缩放。
  - 模式2 下 `Ctrl + 左键拖拽` 平移。

## 导出 JSON 结构

示例（字段与当前实现一致）：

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

说明：`curvePenStyle` 与 `polygonPenStyle` 为 Qt 的 `Qt::PenStyle` 整型值。

## 已知限制

- 目前未提供 CSV 导出。
- 曲线类型转换为直接类型切换与参数重建，不保证严格几何等价。
- 未引入自动化单元测试。

## 项目结构

- `main.cpp`: 程序入口。
- `mainwindow.*`: 主窗口与侧边面板交互逻辑。
- `curvecanvas.*`: 画布渲染、曲线算法、交互、导出与撤回重做状态管理。
- `doc/`: 需求与技术文档。

## 发布清单（Release Checklist）

- 可以在干净环境完成构建与启动。
- 基础交互自测通过：新增曲线、加点、拖拽点、框选、多选、删除。
- 算法自测通过：Bezier / B-Spline / NURBS 均可正常绘制。
- 导出自测通过：JSON 字段完整，PNG/JPG 可打开。
- 撤回重做自测通过：核心编辑动作可回放。
- 文档更新完成：`README.md`、`README.en.md`、`doc/`。
- 打包文件检查：不包含 `build/`、临时文件、IDE 用户文件。

## License

见 `LICENSE.txt`。
