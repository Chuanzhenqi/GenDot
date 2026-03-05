#include "mainwindow.h"

#include <QAction>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QToolBar>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupUi();
    setupConnections();

    resize(1420, 880);
    setWindowTitle("GenDot - Curve Editor");
}

MainWindow::~MainWindow() {}

// ---------------------------------------------------------------------------
// Helper: create a collapsible titled group box wrapping a content widget
// ---------------------------------------------------------------------------
QWidget *MainWindow::makeSectionWidget(const QString &title, QWidget *content)
{
    QGroupBox *box = new QGroupBox(title);
    box->setCheckable(true);
    box->setChecked(true);
    QVBoxLayout *lay = new QVBoxLayout(box);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->setSpacing(4);
    lay->addWidget(content);

    // Collapse / expand on toggle
    connect(box, &QGroupBox::toggled, content, &QWidget::setVisible);
    return box;
}

// ---------------------------------------------------------------------------
void MainWindow::setupUi()
{
    m_undoStack = new QUndoStack(this);

    // ---- root layout ----
    QWidget *root = new QWidget(this);
    QHBoxLayout *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(6, 6, 6, 6);
    rootLayout->setSpacing(6);

    // ---- canvas ----
    m_canvas = new CurveCanvas(root);
    m_canvas->setUndoStack(m_undoStack);

    // ====================================================================
    // Build side-panel content (will be placed inside a QScrollArea)
    // ====================================================================
    QWidget *panelContent = new QWidget;
    QVBoxLayout *panelLay = new QVBoxLayout(panelContent);
    panelLay->setContentsMargins(4, 4, 4, 4);
    panelLay->setSpacing(6);

    // ── Section 1: Mode ──────────────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QFormLayout *fl = new QFormLayout(w);
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(4);

        m_modeCombo = new QComboBox;
        m_modeCombo->addItem("模式1: 坐标轴移动");
        m_modeCombo->addItem("模式2: 选择编辑");
        m_modeCombo->addItem("模式3: 绘图编辑");
        fl->addRow("工作模式", m_modeCombo);

        panelLay->addWidget(makeSectionWidget("工作模式", w));
    }

    // ── Section 2: New Curve ─────────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QVBoxLayout *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);

        QFormLayout *fl = new QFormLayout;
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(4);

        m_curveTypeCombo = new QComboBox;
        m_curveTypeCombo->addItems({"Bezier", "B-Spline", "NURBS"});
        fl->addRow("曲线类型", m_curveTypeCombo);

        m_bSplineStyleCombo = new QComboBox;
        m_bSplineStyleCombo->addItems({"Uniform", "Open Uniform", "Bezier Compatible", "Non Uniform"});
        fl->addRow("节点样式", m_bSplineStyleCombo);

        m_newCurveDegSpin = new QSpinBox;
        m_newCurveDegSpin->setRange(1, 20);
        m_newCurveDegSpin->setValue(3);
        fl->addRow("阶数", m_newCurveDegSpin);

        vl->addLayout(fl);
        m_newCurveBtn = new QPushButton("新增曲线");
        vl->addWidget(m_newCurveBtn);

        panelLay->addWidget(makeSectionWidget("新建曲线", w));
    }

    // ── Section 3: Curve List ────────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QVBoxLayout *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);

        m_curveList = new QListWidget;
        m_curveList->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_curveList->setMinimumHeight(120);
        m_curveList->setMaximumHeight(200);
        vl->addWidget(m_curveList);
        m_deleteCurveBtn = new QPushButton("删除选中曲线");
        vl->addWidget(m_deleteCurveBtn);

        panelLay->addWidget(makeSectionWidget("曲线列表", w));
    }

    // ── Section 4: Convert ───────────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QVBoxLayout *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);

        QFormLayout *fl = new QFormLayout;
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(4);
        m_convertTypeCombo = new QComboBox;
        m_convertTypeCombo->addItems({"Bezier", "B-Spline", "NURBS"});
        fl->addRow("目标类型", m_convertTypeCombo);
        vl->addLayout(fl);

        m_convertBtn = new QPushButton("统一转换选中曲线");
        vl->addWidget(m_convertBtn);

        panelLay->addWidget(makeSectionWidget("曲线转换", w));
    }

    // ── Section 5: Active Curve Properties ──────────────────────────────
    {
        QWidget *w = new QWidget;
        QFormLayout *fl = new QFormLayout(w);
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(4);

        m_activeDegSpin = new QSpinBox;
        m_activeDegSpin->setRange(1, 20);
        m_activeDegSpin->setValue(3);
        m_activeDegSpin->setToolTip("仅 B-Spline / NURBS 曲线有效");
        fl->addRow("曲线阶数", m_activeDegSpin);

        m_showPolygonCheck = new QCheckBox("显示控制多边形");
        m_showPolygonCheck->setChecked(true);
        fl->addRow(m_showPolygonCheck);

        m_showPointsCheck = new QCheckBox("显示控制点");
        m_showPointsCheck->setChecked(true);
        fl->addRow(m_showPointsCheck);

        panelLay->addWidget(makeSectionWidget("当前曲线属性", w));
    }

    // ── Section 6: Active Point ──────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QVBoxLayout *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);

        QFormLayout *fl = new QFormLayout;
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(4);

        m_pointXSpin = new QDoubleSpinBox;
        m_pointXSpin->setRange(-1e6, 1e6);
        m_pointXSpin->setDecimals(4);
        m_pointXSpin->setSingleStep(0.1);
        fl->addRow("坐标 X", m_pointXSpin);

        m_pointYSpin = new QDoubleSpinBox;
        m_pointYSpin->setRange(-1e6, 1e6);
        m_pointYSpin->setDecimals(4);
        m_pointYSpin->setSingleStep(0.1);
        fl->addRow("坐标 Y", m_pointYSpin);

        m_weightSpin = new QDoubleSpinBox;
        m_weightSpin->setRange(0.001, 1000.0);
        m_weightSpin->setSingleStep(0.1);
        m_weightSpin->setValue(1.0);
        m_weightSpin->setToolTip("仅 NURBS 曲线有效");
        fl->addRow("权重(NURBS)", m_weightSpin);

        vl->addLayout(fl);
        m_deletePointBtn = new QPushButton("删除当前控制点");
        vl->addWidget(m_deletePointBtn);

        panelLay->addWidget(makeSectionWidget("当前控制点", w));
    }

    // ── Section 7: Style ─────────────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QVBoxLayout *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);

        QFormLayout *fl = new QFormLayout;
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(4);

        m_curvePenCombo = new QComboBox;
        m_curvePenCombo->addItems({"Solid", "Dash", "Dot", "DashDot"});
        fl->addRow("曲线线型", m_curvePenCombo);

        m_polygonPenCombo = new QComboBox;
        m_polygonPenCombo->addItems({"Solid", "Dash", "Dot", "DashDot"});
        m_polygonPenCombo->setCurrentIndex(1); // default Dash
        fl->addRow("控制多边形线型", m_polygonPenCombo);
        vl->addLayout(fl);

        m_curveColorBtn   = new QPushButton("曲线颜色...");
        m_polygonColorBtn = new QPushButton("控制多边形颜色...");
        m_pointColorBtn   = new QPushButton("控制点颜色...");
        vl->addWidget(m_curveColorBtn);
        vl->addWidget(m_polygonColorBtn);
        vl->addWidget(m_pointColorBtn);

        panelLay->addWidget(makeSectionWidget("样式", w));
    }

    // ── Section 8: Export ────────────────────────────────────────────────
    {
        QWidget *w = new QWidget;
        QVBoxLayout *vl = new QVBoxLayout(w);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);

        m_importJsonBtn  = new QPushButton("导入曲线数据 (JSON)");
        m_exportJsonBtn  = new QPushButton("导出曲线数据 (JSON)");
        m_exportImageBtn = new QPushButton("导出画板图像 (PNG/JPG/SVG)");
        vl->addWidget(m_importJsonBtn);
        vl->addWidget(m_exportJsonBtn);
        vl->addWidget(m_exportImageBtn);

        panelLay->addWidget(makeSectionWidget("导出", w));
    }

    // ── Hint ─────────────────────────────────────────────────────────────
    m_hintLabel = new QLabel(
        "提示:\n"
        "模式1: 拖拽平移, 滚轮缩放\n"
        "模式2: 左键选对象, Ctrl+框选多选\n"
        "  Ctrl+左键拖拽 平移画布\n"
        "  右键 属性菜单, 滚轮缩放\n"
        "模式3: 左键空白加点, Delete删点");
    m_hintLabel->setWordWrap(true);
    m_hintLabel->setStyleSheet("color: #666; font-size: 10px;");
    panelLay->addWidget(m_hintLabel);
    panelLay->addStretch(1);

    // ---- Wrap panel in QScrollArea ----
    QScrollArea *scrollArea = new QScrollArea;
    scrollArea->setWidget(panelContent);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setMinimumWidth(280);
    scrollArea->setMaximumWidth(340);

    rootLayout->addWidget(scrollArea);
    rootLayout->addWidget(m_canvas, 1);
    setCentralWidget(root);

    // ---- Toolbar ----
    QToolBar *editToolbar = addToolBar("Edit");
    QAction *undoAction = m_undoStack->createUndoAction(this, "撤回");
    QAction *redoAction = m_undoStack->createRedoAction(this, "重做");
    undoAction->setShortcut(QKeySequence::Undo);
    redoAction->setShortcut(QKeySequence::Redo);
    editToolbar->addAction(undoAction);
    editToolbar->addAction(redoAction);
}

// ---------------------------------------------------------------------------
void MainWindow::setupConnections()
{
    // Mode combo
    connect(m_modeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (idx == 0)      m_canvas->setMode(EditMode::AxisMove);
        else if (idx == 1) m_canvas->setMode(EditMode::Select);
        else               m_canvas->setMode(EditMode::Draw);
    });

    // Curve type / style for new curves
    connect(m_curveTypeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        m_canvas->setPendingCurveType(curveTypeFromCombo(m_curveTypeCombo));
        // Show degree spin only for B-Spline / NURBS
        const bool hasDeg = (curveTypeFromCombo(m_curveTypeCombo) != CurveType::Bezier);
        m_newCurveDegSpin->setEnabled(hasDeg);
        m_bSplineStyleCombo->setEnabled(hasDeg);
    });

    connect(m_bSplineStyleCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
        const BSplineStyle style = (idx == 0) ? BSplineStyle::Uniform
                                 : (idx == 1) ? BSplineStyle::OpenUniform
                                 : (idx == 2) ? BSplineStyle::BezierCompatible
                                              : BSplineStyle::NonUniform;
        m_canvas->setPendingBSplineStyle(style);
    });

    // New curve button
    connect(m_newCurveBtn, &QPushButton::clicked, this, [this]() {
        m_canvas->addCurve();
    });

    // Delete selected curves
    connect(m_deleteCurveBtn, &QPushButton::clicked, this, [this]() {
        m_canvas->deleteSelectedCurves();
    });

    // Convert
    connect(m_convertBtn, &QPushButton::clicked, this, [this]() {
        m_canvas->convertSelectedCurves(curveTypeFromCombo(m_convertTypeCombo));
    });

    // Active curve degree
    connect(m_activeDegSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        m_canvas->setActiveCurveDegree(v);
    });

    // Polygon / points visibility
    connect(m_showPolygonCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_canvas->setShowPolygonForSelected(checked);
    });
    connect(m_showPointsCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_canvas->setShowPointsForSelected(checked);
    });

    // Curve list
    connect(m_curveList, &QListWidget::itemSelectionChanged, this, [this]() {
        QVector<int> selected;
        for (QListWidgetItem *item : m_curveList->selectedItems()) {
            selected.push_back(item->data(Qt::UserRole).toInt());
        }
        m_canvas->setSelectedCurveIndices(selected);
    });

    // Point XY spinboxes
    connect(m_pointXSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        m_canvas->setActivePointX(v);
    });
    connect(m_pointYSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        m_canvas->setActivePointY(v);
    });

    // Weight
    connect(m_weightSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        m_canvas->setSelectedPointWeight(v);
    });

    // Delete point
    connect(m_deletePointBtn, &QPushButton::clicked, this, [this]() {
        m_canvas->deleteActivePoint();
    });

    // Colors
    connect(m_curveColorBtn, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(Qt::red, this, "选择曲线颜色");
        if (c.isValid()) m_canvas->setCurveColorForSelected(c);
    });
    connect(m_polygonColorBtn, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(Qt::blue, this, "选择控制多边形颜色");
        if (c.isValid()) m_canvas->setPolygonColorForSelected(c);
    });
    connect(m_pointColorBtn, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(Qt::black, this, "选择控制点颜色");
        if (c.isValid()) m_canvas->setPointColorForSelected(c);
    });

    // Pen styles
    connect(m_curvePenCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        m_canvas->setCurvePenStyleForSelected(penStyleFromCombo(m_curvePenCombo));
    });
    connect(m_polygonPenCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        m_canvas->setPolygonPenStyleForSelected(penStyleFromCombo(m_polygonPenCombo));
    });

    // Export JSON
    connect(m_importJsonBtn, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(
            this, "导入控制点数据", QString(), "JSON (*.json)");
        if (path.isEmpty()) return;

        QMessageBox::StandardButton appendChoice = QMessageBox::question(
            this,
            "导入模式",
            "是否追加到当前曲线？\n选择“否”将清空当前曲线后导入。",
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
            QMessageBox::Yes);
        if (appendChoice == QMessageBox::Cancel) return;

        QString err;
        if (!m_canvas->importCurvesFromJson(path, appendChoice == QMessageBox::Yes, &err))
            QMessageBox::critical(this, "导入失败", err);
        else
            QMessageBox::information(this, "导入成功", "曲线数据已导入。");
    });

    // Export JSON
    connect(m_exportJsonBtn, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getSaveFileName(
            this, "导出控制点数据", "curves.json", "JSON (*.json)");
        if (path.isEmpty()) return;
        QString err;
        if (!m_canvas->exportCurvesToJson(path, {}, &err))
            QMessageBox::critical(this, "导出失败", err);
        else
            QMessageBox::information(this, "导出成功", "已导出选中曲线数据。");
    });

    // Export image
    connect(m_exportImageBtn, &QPushButton::clicked, this, [this]() {
        QDialog dlg(this);
        dlg.setWindowTitle("导出图像设置");
        QFormLayout *fl = new QFormLayout(&dlg);

        QSpinBox *wSpin = new QSpinBox;
        wSpin->setRange(64, 16384);
        wSpin->setValue(1920);
        wSpin->setSuffix(" px");
        fl->addRow("宽度", wSpin);

        QSpinBox *hSpin = new QSpinBox;
        hSpin->setRange(64, 16384);
        hSpin->setValue(1080);
        hSpin->setSuffix(" px");
        fl->addRow("高度", hSpin);

        QCheckBox *bgCheck = new QCheckBox("导出背景(网格/坐标轴)");
        bgCheck->setChecked(true);
        fl->addRow(bgCheck);

        const QPointF center = m_canvas->viewCenterWorld();
        QDoubleSpinBox *cxSpin = new QDoubleSpinBox;
        cxSpin->setRange(-1e6, 1e6);
        cxSpin->setDecimals(4);
        cxSpin->setValue(center.x());
        fl->addRow("中心坐标 X", cxSpin);

        QDoubleSpinBox *cySpin = new QDoubleSpinBox;
        cySpin->setRange(-1e6, 1e6);
        cySpin->setDecimals(4);
        cySpin->setValue(center.y());
        fl->addRow("中心坐标 Y", cySpin);

        QDialogButtonBox *btns = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        fl->addRow(btns);
        connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

        if (dlg.exec() != QDialog::Accepted) return;

        const QString path = QFileDialog::getSaveFileName(
            this, "导出画板图像", "canvas.png", "PNG (*.png);;JPEG (*.jpg *.jpeg);;SVG (*.svg)");
        if (path.isEmpty()) return;

        QString err;
        const QString ext = QFileInfo(path).suffix().toLower();
        const QPointF exportCenter(cxSpin->value(), cySpin->value());
        bool ok = false;
        if (ext == "svg") {
            ok = m_canvas->exportCanvasSvg(path, wSpin->value(), hSpin->value(), bgCheck->isChecked(), exportCenter, &err);
        } else {
            ok = m_canvas->exportCanvasImage(path, wSpin->value(), hSpin->value(), bgCheck->isChecked(), exportCenter, &err);
        }

        if (!ok)
            QMessageBox::critical(this, "导出失败", err.isEmpty() ? "未知错误" : err);
        else
            QMessageBox::information(this, "导出成功",
                                     QString("已导出 %1×%2 图像。").arg(wSpin->value()).arg(hSpin->value()));
    });

    // Canvas signals
    connect(m_canvas, &CurveCanvas::contextMenuRequested,
            this, [this](int curveIdx, int pointIdx, const QPoint &screenPos) {
                QMenu menu(this);
                if (curveIdx >= 0) {
                    if (pointIdx >= 0) {
                        menu.addAction("删除控制点", this, [this]() {
                            m_canvas->deleteActivePoint();
                        });
                        const auto &state = m_canvas->currentState();
                        if (curveIdx < state.curves.size() &&
                            state.curves[curveIdx].type == CurveType::NURBS) {
                            menu.addAction("设置权重...", this, [this]() {
                                m_weightSpin->setFocus();
                            });
                        }
                        menu.addSeparator();
                    }
                    menu.addAction("曲线颜色...", this, [this]() {
                        const QColor c = QColorDialog::getColor(Qt::red, this, "曲线颜色");
                        if (c.isValid()) m_canvas->setCurveColorForSelected(c);
                    });
                    menu.addAction("控制多边形颜色...", this, [this]() {
                        const QColor c = QColorDialog::getColor(Qt::blue, this, "控制多边形颜色");
                        if (c.isValid()) m_canvas->setPolygonColorForSelected(c);
                    });
                    menu.addAction("控制点颜色...", this, [this]() {
                        const QColor c = QColorDialog::getColor(Qt::black, this, "控制点颜色");
                        if (c.isValid()) m_canvas->setPointColorForSelected(c);
                    });
                    menu.addSeparator();
                    menu.addAction("转换为 Bezier",  this, [this]() { m_canvas->convertSelectedCurves(CurveType::Bezier);  });
                    menu.addAction("转换为 B-Spline", this, [this]() { m_canvas->convertSelectedCurves(CurveType::BSpline); });
                    menu.addAction("转换为 NURBS",   this, [this]() { m_canvas->convertSelectedCurves(CurveType::NURBS);   });
                    menu.addSeparator();
                    // Visibility toggles
                    const auto &st = m_canvas->currentState();
                    if (curveIdx < st.curves.size()) {
                        const bool polyVis = st.curves[curveIdx].style.showPolygon;
                        const bool ptVis   = st.curves[curveIdx].style.showPoints;
                        menu.addAction(polyVis ? "隐藏控制多边形" : "显示控制多边形", this, [this, polyVis]() {
                            m_canvas->setShowPolygonForSelected(!polyVis);
                        });
                        menu.addAction(ptVis ? "隐藏控制点" : "显示控制点", this, [this, ptVis]() {
                            m_canvas->setShowPointsForSelected(!ptVis);
                        });
                        menu.addSeparator();
                    }
                    menu.addAction("删除选中曲线", this, [this]() { m_canvas->deleteSelectedCurves(); });
                }
                if (!menu.actions().isEmpty()) menu.exec(screenPos);
            });

    connect(m_canvas, &CurveCanvas::curvesChanged,
            this, [this](const QVector<CurveData> &curves, const QVector<int> &sel, int active) {
                refreshCurveList(curves, sel, active);

                // Sync active degree spin
                const bool hasCurve = (active >= 0 && active < curves.size());
                const bool isDegCurve = hasCurve &&
                    (curves[active].type == CurveType::BSpline ||
                     curves[active].type == CurveType::NURBS);
                m_activeDegSpin->setEnabled(isDegCurve);
                if (isDegCurve) {
                    m_activeDegSpin->blockSignals(true);
                    m_activeDegSpin->setValue(curves[active].degree);
                    m_activeDegSpin->blockSignals(false);
                }

                // Sync visibility checkboxes
                m_showPolygonCheck->setEnabled(hasCurve);
                m_showPointsCheck->setEnabled(hasCurve);
                if (hasCurve) {
                    m_showPolygonCheck->blockSignals(true);
                    m_showPointsCheck->blockSignals(true);
                    m_showPolygonCheck->setChecked(curves[active].style.showPolygon);
                    m_showPointsCheck->setChecked(curves[active].style.showPoints);
                    m_showPolygonCheck->blockSignals(false);
                    m_showPointsCheck->blockSignals(false);
                }
            });

    connect(m_canvas, &CurveCanvas::selectionChanged,
            this, [this](int /*activeCurve*/, int activePoint, double weight, double px, double py) {
                const bool hasPoint = (activePoint >= 0);
                m_deletePointBtn->setEnabled(hasPoint);
                m_pointXSpin->setEnabled(hasPoint);
                m_pointYSpin->setEnabled(hasPoint);

                m_pointXSpin->blockSignals(true);
                m_pointYSpin->blockSignals(true);
                m_weightSpin->blockSignals(true);

                m_pointXSpin->setValue(hasPoint ? px : 0.0);
                m_pointYSpin->setValue(hasPoint ? py : 0.0);
                m_weightSpin->setValue(weight);
                m_weightSpin->setEnabled(hasPoint);

                m_pointXSpin->blockSignals(false);
                m_pointYSpin->blockSignals(false);
                m_weightSpin->blockSignals(false);
            });

    // ---- Initialise defaults ----
    m_modeCombo->setCurrentIndex(2);           // Draw mode
    m_curveTypeCombo->setCurrentIndex(0);      // Bezier
    m_bSplineStyleCombo->setCurrentIndex(1);   // Open Uniform
    m_bSplineStyleCombo->setEnabled(false);
    m_newCurveDegSpin->setEnabled(false);

    m_canvas->setPendingCurveType(CurveType::Bezier);
    m_canvas->setPendingBSplineStyle(BSplineStyle::OpenUniform);

    m_deletePointBtn->setEnabled(false);
    m_pointXSpin->setEnabled(false);
    m_pointYSpin->setEnabled(false);
    m_weightSpin->setEnabled(false);
    m_activeDegSpin->setEnabled(false);
    m_showPolygonCheck->setEnabled(false);
    m_showPointsCheck->setEnabled(false);

    refreshCurveList(m_canvas->currentState().curves,
                     m_canvas->currentState().selectedCurves,
                     m_canvas->currentState().activeCurve);
}

// ---------------------------------------------------------------------------
void MainWindow::refreshCurveList(const QVector<CurveData> &curves,
                                  const QVector<int> &selectedIndices,
                                  int activeCurve)
{
    m_curveList->blockSignals(true);
    m_curveList->clear();

    for (int i = 0; i < curves.size(); ++i) {
        const CurveData &curve = curves[i];
        const QString typeText =
            (curve.type == CurveType::Bezier) ? "Bezier" :
            (curve.type == CurveType::BSpline) ? "B-Spline" : "NURBS";

        QString text = QString("%1 [%2] pts=%3")
                           .arg(curve.name)
                           .arg(typeText)
                           .arg(curve.controlPoints.size());
        if (i == activeCurve) text.prepend("▶ ");

        QListWidgetItem *item = new QListWidgetItem(text, m_curveList);
        item->setData(Qt::UserRole, i);
        item->setSelected(selectedIndices.contains(i));
    }

    m_curveList->blockSignals(false);
}

// ---------------------------------------------------------------------------
CurveType MainWindow::curveTypeFromCombo(QComboBox *combo) const
{
    const QString text = combo->currentText();
    if (text.contains("Bezier", Qt::CaseInsensitive)) return CurveType::Bezier;
    if (text.contains("B-Spline", Qt::CaseInsensitive) ||
        text.contains("BSpline",  Qt::CaseInsensitive)) return CurveType::BSpline;
    return CurveType::NURBS;
}

Qt::PenStyle MainWindow::penStyleFromCombo(QComboBox *combo) const
{
    const QString text = combo->currentText();
    if (text == "Dash")    return Qt::DashLine;
    if (text == "Dot")     return Qt::DotLine;
    if (text == "DashDot") return Qt::DashDotLine;
    return Qt::SolidLine;
}

