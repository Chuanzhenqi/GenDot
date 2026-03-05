#include "curvecanvas.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QFile>
#include <QLineF>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSvgGenerator>
#include <QUndoCommand>
#include <QUndoStack>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

int CurveCanvas::s_curveCounter = 1;

class CurveCanvas::StateCommand : public QUndoCommand
{
public:
    StateCommand(CurveCanvas *canvas,
                 EditorState beforeState,
                 EditorState afterState,
                 const QString &text)
        : m_canvas(canvas)
        , m_before(std::move(beforeState))
        , m_after(std::move(afterState))
    {
        setText(text);
    }

    void undo() override
    {
        m_canvas->applyState(m_before);
    }

    void redo() override
    {
        m_canvas->applyState(m_after);
    }

private:
    CurveCanvas *m_canvas;
    EditorState m_before;
    EditorState m_after;
};

CurveCanvas::CurveCanvas(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_state.axisOriginPx = QPointF(420.0, 340.0);
    addCurve();
}

void CurveCanvas::setUndoStack(QUndoStack *undoStack)
{
    m_undoStack = undoStack;
}

void CurveCanvas::setMode(EditMode mode)
{
    m_mode = mode;
    m_isDraggingAxis = false;
    m_isDraggingPoint = false;
    m_isDraggingCurve = false;
    m_isPanning = false;
    m_isRubberBand = false;
    m_rubberBandRect = QRect();
    emit modeChanged(mode);
    update();
}

void CurveCanvas::setPendingCurveType(CurveType type)
{
    m_pendingCurveType = type;
}

void CurveCanvas::setPendingBSplineStyle(BSplineStyle style)
{
    m_pendingBSplineStyle = style;
}

const EditorState &CurveCanvas::currentState() const
{
    return m_state;
}

void CurveCanvas::applyState(const EditorState &state)
{
    m_state = state;
    if (m_state.activeCurve >= m_state.curves.size()) {
        m_state.activeCurve = m_state.curves.isEmpty() ? -1 : m_state.curves.size() - 1;
    }
    if (m_state.activeCurve < 0) {
        m_state.activePoint = -1;
    }
    emitStateSignals();
    update();
}

void CurveCanvas::addCurve()
{
    const EditorState before = m_state;

    CurveData curve;
    curve.id = QString("curve-%1").arg(s_curveCounter++, 3, 10, QChar('0'));
    curve.name = QString("Curve %1").arg(s_curveCounter - 1);
    curve.type = m_pendingCurveType;
    curve.bSplineStyle = m_pendingBSplineStyle;
    curve.degree = 3;
    ensureWeightsAndKnots(curve);

    m_state.curves.push_back(curve);
    m_state.activeCurve = m_state.curves.size() - 1;
    m_state.activePoint = -1;
    m_state.selectedCurves = {m_state.activeCurve};

    commitState("Add Curve", before);
}

void CurveCanvas::setSelectedCurveIndices(const QVector<int> &indices)
{
    EditorState next = m_state;
    next.selectedCurves = normalizedSelection(indices);
    if (!next.selectedCurves.isEmpty()) {
        next.activeCurve = next.selectedCurves.last();
    }
    if (next.activeCurve < 0 || next.activeCurve >= next.curves.size()) {
        next.activePoint = -1;
    }
    applyState(next);
}

void CurveCanvas::deleteSelectedCurves()
{
    if (m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    QVector<int> sorted = normalizedSelection(m_state.selectedCurves);
    std::sort(sorted.begin(), sorted.end(), std::greater<int>());

    for (int idx : sorted) {
        if (validCurveIndex(idx)) {
            m_state.curves.removeAt(idx);
        }
    }

    if (m_state.curves.isEmpty()) {
        m_state.activeCurve = -1;
        m_state.activePoint = -1;
        m_state.selectedCurves.clear();
    } else {
        const int lastCurve = static_cast<int>(m_state.curves.size()) - 1;
        m_state.activeCurve = std::min(before.activeCurve, lastCurve);
        m_state.selectedCurves = {m_state.activeCurve};
        m_state.activePoint = -1;
    }

    commitState("Delete Curve", before);
}

void CurveCanvas::convertSelectedCurves(CurveType targetType)
{
    if (m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        if (!validCurveIndex(idx)) {
            continue;
        }
        CurveData &curve = m_state.curves[idx];
        curve.type = targetType;
        if (targetType == CurveType::Bezier) {
            curve.knots.clear();
            curve.weights.fill(1.0, curve.controlPoints.size());
        } else if (targetType == CurveType::BSpline) {
            curve.bSplineStyle = m_pendingBSplineStyle;
            curve.weights.fill(1.0, curve.controlPoints.size());
            curve.knots = generateKnots(curve);
        } else {
            curve.bSplineStyle = m_pendingBSplineStyle;
            if (curve.weights.size() != curve.controlPoints.size()) {
                curve.weights.fill(1.0, curve.controlPoints.size());
            }
            curve.knots = generateKnots(curve);
        }
    }

    commitState("Convert Curve", before);
}

void CurveCanvas::deleteActivePoint()
{
    if (!validCurveIndex(m_state.activeCurve) || m_state.activePoint < 0) {
        return;
    }

    CurveData &curve = m_state.curves[m_state.activeCurve];
    if (m_state.activePoint >= curve.controlPoints.size()) {
        return;
    }

    const EditorState before = m_state;
    curve.controlPoints.removeAt(m_state.activePoint);
    if (curve.weights.size() > m_state.activePoint) {
        curve.weights.removeAt(m_state.activePoint);
    }
    const int lastPoint = static_cast<int>(curve.controlPoints.size()) - 1;
    m_state.activePoint = std::min(m_state.activePoint, lastPoint);
    ensureWeightsAndKnots(curve);

    commitState("Delete Point", before);
}

void CurveCanvas::setSelectedPointWeight(double weight)
{
    if (!validCurveIndex(m_state.activeCurve) || m_state.activePoint < 0) {
        return;
    }

    CurveData &curve = m_state.curves[m_state.activeCurve];
    if (curve.type != CurveType::NURBS || m_state.activePoint >= curve.weights.size()) {
        return;
    }

    const EditorState before = m_state;
    curve.weights[m_state.activePoint] = std::max(0.001, weight);
    commitState("Change Weight", before);
}

double CurveCanvas::selectedPointWeight() const
{
    if (!validCurveIndex(m_state.activeCurve) || m_state.activePoint < 0) {
        return 1.0;
    }

    const CurveData &curve = m_state.curves[m_state.activeCurve];
    if (m_state.activePoint >= curve.weights.size()) {
        return 1.0;
    }
    return curve.weights[m_state.activePoint];
}

void CurveCanvas::setActiveCurveDegree(int degree)
{
    if (!validCurveIndex(m_state.activeCurve)) {
        return;
    }
    CurveData &curve = m_state.curves[m_state.activeCurve];
    if (curve.type == CurveType::Bezier) {
        return;
    }
    const int maxDeg = std::max(1, static_cast<int>(curve.controlPoints.size()) - 1);
    const int newDeg = std::clamp(degree, 1, maxDeg);
    if (newDeg == curve.degree) {
        return;
    }
    const EditorState before = m_state;
    curve.degree = newDeg;
    ensureWeightsAndKnots(curve);
    commitState("Change Degree", before);
}

int CurveCanvas::activeCurveDegree() const
{
    if (!validCurveIndex(m_state.activeCurve)) {
        return 0;
    }
    return m_state.curves[m_state.activeCurve].degree;
}

void CurveCanvas::setActivePointX(double x)
{
    if (!validCurveIndex(m_state.activeCurve) || m_state.activePoint < 0) {
        return;
    }
    CurveData &curve = m_state.curves[m_state.activeCurve];
    if (m_state.activePoint >= curve.controlPoints.size()) {
        return;
    }
    const EditorState before = m_state;
    curve.controlPoints[m_state.activePoint].setX(x);
    ensureWeightsAndKnots(curve);
    commitState("Move Point", before);
}

void CurveCanvas::setActivePointY(double y)
{
    if (!validCurveIndex(m_state.activeCurve) || m_state.activePoint < 0) {
        return;
    }
    CurveData &curve = m_state.curves[m_state.activeCurve];
    if (m_state.activePoint >= curve.controlPoints.size()) {
        return;
    }
    const EditorState before = m_state;
    curve.controlPoints[m_state.activePoint].setY(y);
    ensureWeightsAndKnots(curve);
    commitState("Move Point", before);
}

bool CurveCanvas::exportCanvasImage(const QString &filePath,
                                    int widthPx,
                                    int heightPx,
                                    bool withBackground,
                                    const QPointF &centerWorld,
                                    QString *error) const
{
    QImage image(widthPx, heightPx, QImage::Format_ARGB32_Premultiplied);
    image.fill(withBackground ? Qt::white : Qt::transparent);

    const double scaleX = static_cast<double>(widthPx) / std::max(1, width());
    const double scaleY = static_cast<double>(heightPx) / std::max(1, height());
    const double scale = std::min(scaleX, scaleY);
    const double scaledPPU = m_pixelsPerUnit * scale;
    const QPointF imageCenter(widthPx * 0.5, heightPx * 0.5);
    const QPointF scaledOrigin(imageCenter.x() - centerWorld.x() * scaledPPU,
                               imageCenter.y() + centerWorld.y() * scaledPPU);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderScene(painter, widthPx, heightPx, scaledOrigin, scaledPPU, withBackground);
    painter.end();

    if (!image.save(filePath)) {
        if (error) {
            *error = QString("Failed to save image to: %1").arg(filePath);
        }
        return false;
    }
    return true;
}

bool CurveCanvas::exportCanvasSvg(const QString &filePath,
                                  int widthPx,
                                  int heightPx,
                                  bool withBackground,
                                  const QPointF &centerWorld,
                                  QString *error) const
{
    QSvgGenerator generator;
    generator.setFileName(filePath);
    generator.setSize(QSize(widthPx, heightPx));
    generator.setViewBox(QRect(0, 0, widthPx, heightPx));
    generator.setTitle("GenDot Curve Export");

    QPainter painter;
    if (!painter.begin(&generator)) {
        if (error) {
            *error = QString("Failed to write svg file: %1").arg(filePath);
        }
        return false;
    }
    painter.setRenderHint(QPainter::Antialiasing, true);

    const double scaleX = static_cast<double>(widthPx) / std::max(1, width());
    const double scaleY = static_cast<double>(heightPx) / std::max(1, height());
    const double scale = std::min(scaleX, scaleY);
    const double scaledPPU = m_pixelsPerUnit * scale;
    const QPointF imageCenter(widthPx * 0.5, heightPx * 0.5);
    const QPointF scaledOrigin(imageCenter.x() - centerWorld.x() * scaledPPU,
                               imageCenter.y() + centerWorld.y() * scaledPPU);

    renderScene(painter, widthPx, heightPx, scaledOrigin, scaledPPU, withBackground);
    painter.end();
    return true;
}

void CurveCanvas::setCurveColorForSelected(const QColor &color)
{
    if (!color.isValid() || m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.curveColor = color;
    }
    commitState("Change Curve Color", before);
}

void CurveCanvas::setPolygonColorForSelected(const QColor &color)
{
    if (!color.isValid() || m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.polygonColor = color;
    }
    commitState("Change Polygon Color", before);
}

void CurveCanvas::setPointColorForSelected(const QColor &color)
{
    if (!color.isValid() || m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.pointColor = color;
    }
    commitState("Change Point Color", before);
}

void CurveCanvas::setCurvePenStyleForSelected(Qt::PenStyle style)
{
    if (m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.curvePenStyle = style;
    }
    commitState("Change Curve Style", before);
}

void CurveCanvas::setPolygonPenStyleForSelected(Qt::PenStyle style)
{
    if (m_state.selectedCurves.isEmpty()) {
        return;
    }

    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.polygonPenStyle = style;
    }
    commitState("Change Polygon Style", before);
}

void CurveCanvas::setShowPolygonForSelected(bool show)
{
    if (m_state.selectedCurves.isEmpty()) {
        return;
    }
    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.showPolygon = show;
    }
    commitState("Toggle Polygon Visibility", before);
}

void CurveCanvas::setShowPointsForSelected(bool show)
{
    if (m_state.selectedCurves.isEmpty()) {
        return;
    }
    const EditorState before = m_state;
    for (int idx : normalizedSelection(m_state.selectedCurves)) {
        m_state.curves[idx].style.showPoints = show;
    }
    commitState("Toggle Points Visibility", before);
}

bool CurveCanvas::exportCurvesToJson(const QString &filePath, const QVector<int> &indices, QString *error) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = file.errorString();
        }
        return false;
    }

    QJsonObject root;
    root["version"] = "1.0";

    QJsonArray curvesJson;
    QVector<int> selected = indices.isEmpty() ? normalizedSelection(m_state.selectedCurves)
                                              : normalizedSelection(indices);
    if (selected.isEmpty()) {
        for (int i = 0; i < m_state.curves.size(); ++i) {
            selected.push_back(i);
        }
    }
    for (int idx : selected) {
        if (!validCurveIndex(idx)) {
            continue;
        }
        CurveData curve = m_state.curves[idx];
        ensureWeightsAndKnots(curve);

        QJsonObject curveObj;
        curveObj["id"] = curve.id;
        curveObj["name"] = curve.name;
        curveObj["type"] = (curve.type == CurveType::Bezier) ? "Bezier"
                           : (curve.type == CurveType::BSpline) ? "B-Spline"
                                                                 : "NURBS";
        curveObj["degree"] = curve.degree;
        curveObj["bsplineStyle"] = (curve.bSplineStyle == BSplineStyle::Uniform) ? "Uniform"
                                : (curve.bSplineStyle == BSplineStyle::OpenUniform) ? "OpenUniform"
                                : (curve.bSplineStyle == BSplineStyle::BezierCompatible) ? "BezierCompatible"
                                                                                          : "NonUniform";

        QJsonArray points;
        for (const QPointF &pt : curve.controlPoints) {
            QJsonArray item;
            item.append(pt.x());
            item.append(pt.y());
            points.append(item);
        }
        curveObj["controlPoints"] = points;

        QJsonArray weights;
        for (double w : curve.weights) {
            weights.append(w);
        }
        curveObj["weights"] = weights;

        QJsonArray knots;
        for (double k : curve.knots) {
            knots.append(k);
        }
        curveObj["knots"] = knots;

        QJsonObject style;
        style["curveColor"] = curve.style.curveColor.name();
        style["polygonColor"] = curve.style.polygonColor.name();
        style["pointColor"] = curve.style.pointColor.name();
        style["curvePenStyle"] = static_cast<int>(curve.style.curvePenStyle);
        style["polygonPenStyle"] = static_cast<int>(curve.style.polygonPenStyle);
        curveObj["style"] = style;

        curvesJson.append(curveObj);
    }

    root["curves"] = curvesJson;

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

bool CurveCanvas::importCurvesFromJson(const QString &filePath, bool append, QString *error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = file.errorString();
        }
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error) {
            *error = pe.errorString().isEmpty() ? "Invalid JSON document" : pe.errorString();
        }
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray curvesJson = root.value("curves").toArray();
    if (curvesJson.isEmpty()) {
        if (error) {
            *error = "No curves found in JSON";
        }
        return false;
    }

    const EditorState before = m_state;
    if (!append) {
        m_state.curves.clear();
        m_state.selectedCurves.clear();
        m_state.activeCurve = -1;
        m_state.activePoint = -1;
    }

    QVector<int> importedIndices;
    for (const QJsonValue &v : curvesJson) {
        if (!v.isObject()) {
            continue;
        }
        const QJsonObject obj = v.toObject();
        CurveData c;
        c.id = obj.value("id").toString();
        c.name = obj.value("name").toString();
        if (c.id.isEmpty()) {
            c.id = QString("curve-%1").arg(s_curveCounter++, 3, 10, QChar('0'));
        }
        if (c.name.isEmpty()) {
            c.name = QString("Curve %1").arg(s_curveCounter - 1);
        }

        const QString type = obj.value("type").toString();
        if (type.compare("Bezier", Qt::CaseInsensitive) == 0) c.type = CurveType::Bezier;
        else if (type.contains("B-Spline", Qt::CaseInsensitive) || type.contains("BSpline", Qt::CaseInsensitive)) c.type = CurveType::BSpline;
        else c.type = CurveType::NURBS;

        c.degree = std::max(1, obj.value("degree").toInt(3));

        const QString style = obj.value("bsplineStyle").toString();
        if (style.compare("Uniform", Qt::CaseInsensitive) == 0) c.bSplineStyle = BSplineStyle::Uniform;
        else if (style.compare("BezierCompatible", Qt::CaseInsensitive) == 0) c.bSplineStyle = BSplineStyle::BezierCompatible;
        else if (style.compare("NonUniform", Qt::CaseInsensitive) == 0) c.bSplineStyle = BSplineStyle::NonUniform;
        else c.bSplineStyle = BSplineStyle::OpenUniform;

        const QJsonArray points = obj.value("controlPoints").toArray();
        for (const QJsonValue &pv : points) {
            const QJsonArray pair = pv.toArray();
            if (pair.size() >= 2) {
                c.controlPoints.push_back(QPointF(pair[0].toDouble(), pair[1].toDouble()));
            }
        }

        const QJsonArray ws = obj.value("weights").toArray();
        for (const QJsonValue &wv : ws) {
            c.weights.push_back(std::max(0.001, wv.toDouble(1.0)));
        }

        const QJsonObject styleObj = obj.value("style").toObject();
        if (!styleObj.isEmpty()) {
            const QColor curveColor(styleObj.value("curveColor").toString());
            const QColor polygonColor(styleObj.value("polygonColor").toString());
            const QColor pointColor(styleObj.value("pointColor").toString());
            if (curveColor.isValid()) c.style.curveColor = curveColor;
            if (polygonColor.isValid()) c.style.polygonColor = polygonColor;
            if (pointColor.isValid()) c.style.pointColor = pointColor;
            c.style.curvePenStyle = static_cast<Qt::PenStyle>(styleObj.value("curvePenStyle").toInt(static_cast<int>(Qt::SolidLine)));
            c.style.polygonPenStyle = static_cast<Qt::PenStyle>(styleObj.value("polygonPenStyle").toInt(static_cast<int>(Qt::DashLine)));
            c.style.showPolygon = styleObj.value("showPolygon").toBool(true);
            c.style.showPoints = styleObj.value("showPoints").toBool(true);
        }

        ensureWeightsAndKnots(c);
        if (c.controlPoints.size() < 2) {
            continue;
        }

        m_state.curves.push_back(c);
        importedIndices.push_back(m_state.curves.size() - 1);
    }

    if (importedIndices.isEmpty()) {
        if (error) {
            *error = "No valid curve data found";
        }
        return false;
    }

    m_state.selectedCurves = importedIndices;
    m_state.activeCurve = importedIndices.last();
    m_state.activePoint = -1;
    commitState("Import Curves", before);
    return true;
}

void CurveCanvas::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    renderScene(painter, width(), height(), m_state.axisOriginPx, m_pixelsPerUnit, true);

    // Draw rubber-band selection rectangle in Select mode
    if (m_mode == EditMode::Select && m_isRubberBand && !m_rubberBandRect.isNull()) {
        painter.setPen(QPen(QColor(60, 120, 220), 1, Qt::DashLine));
        painter.setBrush(QColor(60, 120, 220, 40));
        painter.drawRect(m_rubberBandRect);
    }

}
QPointF CurveCanvas::viewCenterWorld() const
{
    return screenToWorld(QPointF(width() * 0.5, height() * 0.5));
}


void CurveCanvas::mousePressEvent(QMouseEvent *event)
{
    setFocus();
    m_lastMousePos = event->pos();

    // ---------- Select mode ----------
    if (m_mode == EditMode::Select) {
        if (event->button() == Qt::RightButton) {
            // Right-click: check if we hit a point or curve and emit context menu
            int curveIdx = -1;
            int pointIdx = -1;
            if (hitControlPoint(event->pos(), &curveIdx, &pointIdx)) {
                m_state.activeCurve = curveIdx;
                m_state.activePoint = pointIdx;
                if (!m_state.selectedCurves.contains(curveIdx)) {
                    m_state.selectedCurves = {curveIdx};
                }
                emitStateSignals();
                update();
            } else {
                const int hit = hitCurve(event->pos());
                if (hit >= 0) {
                    m_state.activeCurve = hit;
                    m_state.activePoint = -1;
                    if (!m_state.selectedCurves.contains(hit)) {
                        m_state.selectedCurves = {hit};
                    }
                    emitStateSignals();
                    update();
                    curveIdx = hit;
                }
            }
            emit contextMenuRequested(curveIdx, pointIdx, event->globalPos());
            return;
        }

        if (event->button() == Qt::LeftButton) {
            // Ctrl+left drag = pan canvas
            if (event->modifiers() & Qt::ControlModifier) {
                m_isPanning = true;
                m_dragStartState = m_state;
                return;
            }

            int curveIdx = -1;
            int pointIdx = -1;
            if (hitControlPoint(event->pos(), &curveIdx, &pointIdx)) {
                // Ctrl: toggle curve in selection; otherwise select and start drag
                if (event->modifiers() & Qt::ControlModifier) {
                    if (m_state.selectedCurves.contains(curveIdx)) {
                        m_state.selectedCurves.removeAll(curveIdx);
                        if (m_state.activeCurve == curveIdx) {
                            m_state.activeCurve = m_state.selectedCurves.isEmpty() ? -1 : m_state.selectedCurves.last();
                        }
                    } else {
                        m_state.selectedCurves.push_back(curveIdx);
                        m_state.activeCurve = curveIdx;
                    }
                    m_state.activePoint = -1;
                } else {
                    if (!m_state.selectedCurves.contains(curveIdx)) {
                        m_state.selectedCurves = {curveIdx};
                    }
                    m_state.activeCurve = curveIdx;
                    m_state.activePoint = pointIdx;
                    m_isDraggingPoint = true;
                    m_dragStartState = m_state;
                }
                emitStateSignals();
                update();
                return;
            }

            const int hitCurveIdx = hitCurve(event->pos());
            if (hitCurveIdx >= 0) {
                if (event->modifiers() & Qt::ControlModifier) {
                    if (m_state.selectedCurves.contains(hitCurveIdx)) {
                        m_state.selectedCurves.removeAll(hitCurveIdx);
                        if (m_state.activeCurve == hitCurveIdx) {
                            m_state.activeCurve = m_state.selectedCurves.isEmpty() ? -1 : m_state.selectedCurves.last();
                        }
                    } else {
                        m_state.selectedCurves.push_back(hitCurveIdx);
                        m_state.activeCurve = hitCurveIdx;
                    }
                    m_state.activePoint = -1;
                } else {
                    if (!m_state.selectedCurves.contains(hitCurveIdx)) {
                        m_state.selectedCurves = {hitCurveIdx};
                    }
                    m_state.activeCurve = hitCurveIdx;
                    m_state.activePoint = -1;
                    // Start dragging all selected curves
                    m_isDraggingCurve = true;
                    m_dragStartState = m_state;
                }
                emitStateSignals();
                update();
                return;
            }

            // Clicked empty space: start rubber-band
            m_state.selectedCurves.clear();
            m_state.activeCurve = -1;
            m_state.activePoint = -1;
            emitStateSignals();
            m_isRubberBand = true;
            m_rubberBandOrigin = event->pos();
            m_rubberBandRect = QRect();
            update();
        }
        return;
    }

    // ---------- AxisMove mode ----------
    if (m_mode == EditMode::AxisMove) {
        if (event->button() == Qt::LeftButton) {
            m_isDraggingAxis = true;
            m_dragStartState = m_state;
        }
        return;
    }

    // ---------- Draw mode ----------
    if (event->button() != Qt::LeftButton) {
        return;
    }

    int curveIdx = -1;
    int pointIdx = -1;
    if (hitControlPoint(event->pos(), &curveIdx, &pointIdx)) {
        m_state.activeCurve = curveIdx;
        m_state.activePoint = pointIdx;
        m_state.selectedCurves = {curveIdx};
        m_isDraggingPoint = true;
        m_dragStartState = m_state;
        emitStateSignals();
        update();
        return;
    }

    // In Draw mode, clicking a curve body does NOT switch the active curve ¡ª
    // it just falls through to add a point to the currently active curve.

    // Click on empty space: add point to active curve (create one if needed)
    if (!validCurveIndex(m_state.activeCurve)) {
        addCurve();
        if (!validCurveIndex(m_state.activeCurve)) {
            return;
        }
    }

    const EditorState before = m_state;
    CurveData &curve = m_state.curves[m_state.activeCurve];
    curve.controlPoints.push_back(screenToWorld(event->pos()));
    curve.weights.push_back(1.0);
    m_state.activePoint = curve.controlPoints.size() - 1;
    ensureWeightsAndKnots(curve);
    commitState("Add Point", before);
}

void CurveCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_mode == EditMode::AxisMove && m_isDraggingAxis) {
        QPoint delta = event->pos() - m_lastMousePos;
        m_state.axisOriginPx += delta;
        m_lastMousePos = event->pos();
        emitStateSignals();
        update();
        return;
    }

    if (m_mode == EditMode::Select) {
        if (m_isPanning) {
            const QPoint delta = event->pos() - m_lastMousePos;
            m_state.axisOriginPx += delta;
            m_lastMousePos = event->pos();
            emitStateSignals();
            update();
            return;
        }
        if (m_isDraggingCurve && !m_state.selectedCurves.isEmpty()) {
            const QPointF worldPrev = screenToWorld(m_lastMousePos);
            const QPointF worldCurr = screenToWorld(event->pos());
            const QPointF delta = worldCurr - worldPrev;
            m_lastMousePos = event->pos();
            for (int idx : m_state.selectedCurves) {
                if (!validCurveIndex(idx)) continue;
                for (QPointF &pt : m_state.curves[idx].controlPoints) {
                    pt += delta;
                }
                ensureWeightsAndKnots(m_state.curves[idx]);
            }
            emitStateSignals();
            update();
            return;
        }
        if (m_isDraggingPoint && validCurveIndex(m_state.activeCurve)) {
            CurveData &curve = m_state.curves[m_state.activeCurve];
            if (m_state.activePoint >= 0 && m_state.activePoint < curve.controlPoints.size()) {
                curve.controlPoints[m_state.activePoint] = screenToWorld(event->pos());
                ensureWeightsAndKnots(curve);
                emitStateSignals();
                update();
            }
        } else if (m_isRubberBand) {
            m_rubberBandRect = QRect(m_rubberBandOrigin, event->pos()).normalized();
            update();
        }
        return;
    }

    if (m_mode != EditMode::Draw || !m_isDraggingPoint || !validCurveIndex(m_state.activeCurve)) {
        return;
    }

    CurveData &curve = m_state.curves[m_state.activeCurve];
    if (m_state.activePoint < 0 || m_state.activePoint >= curve.controlPoints.size()) {
        return;
    }

    curve.controlPoints[m_state.activePoint] = screenToWorld(event->pos());
    ensureWeightsAndKnots(curve);
    emitStateSignals();
    update();
}

void CurveCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (m_isDraggingAxis) {
        m_isDraggingAxis = false;
        commitState("Move Axis", m_dragStartState);
    }

    if (m_isPanning) {
        m_isPanning = false;
        commitState("Pan Canvas", m_dragStartState);
    }

    if (m_isDraggingCurve) {
        m_isDraggingCurve = false;
        commitState("Move Curve", m_dragStartState);
    }

    if (m_isDraggingPoint) {
        m_isDraggingPoint = false;
        commitState("Move Point", m_dragStartState);
    }

    if (m_isRubberBand) {
        m_isRubberBand = false;
        // Select all curves whose at least one control point falls inside the rect
        if (!m_rubberBandRect.isNull()) {
            const bool addToSel = (event->modifiers() & Qt::ControlModifier);
            QVector<int> newSel = addToSel ? m_state.selectedCurves : QVector<int>{};
            for (int i = 0; i < m_state.curves.size(); ++i) {
                const CurveData &c = m_state.curves[i];
                bool hit = false;
                for (const QPointF &wp : c.controlPoints) {
                    if (m_rubberBandRect.contains(worldToScreen(wp).toPoint())) {
                        hit = true;
                        break;
                    }
                }
                if (hit && !newSel.contains(i)) {
                    newSel.push_back(i);
                }
            }
            std::sort(newSel.begin(), newSel.end());
            m_state.selectedCurves = newSel;
            m_state.activeCurve = newSel.isEmpty() ? -1 : newSel.last();
            m_state.activePoint = -1;
            emitStateSignals();
        }
        m_rubberBandRect = QRect();
        update();
    }
}

void CurveCanvas::wheelEvent(QWheelEvent *event)
{
    if (m_mode == EditMode::AxisMove || m_mode == EditMode::Select || m_mode == EditMode::Draw) {
        const double factor = (event->angleDelta().y() > 0) ? 1.15 : (1.0 / 1.15);
        const QPointF cursorPos = event->position();
        const QPointF worldUnderCursor = screenToWorld(cursorPos);
        m_pixelsPerUnit = std::clamp(m_pixelsPerUnit * factor, 4.0, 400.0);
        m_state.axisOriginPx = cursorPos - QPointF(worldUnderCursor.x() * m_pixelsPerUnit,
                                                    -worldUnderCursor.y() * m_pixelsPerUnit);
        emitStateSignals();
        update();
        event->accept();
        return;
    }
    QWidget::wheelEvent(event);
}

void CurveCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        deleteActivePoint();
        return;
    }

    if ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_A) {
        QVector<int> all;
        for (int i = 0; i < m_state.curves.size(); ++i) {
            all.push_back(i);
        }
        setSelectedCurveIndices(all);
        return;
    }

    QWidget::keyPressEvent(event);
}

QPointF CurveCanvas::worldToScreen(const QPointF &world) const
{
    return QPointF(m_state.axisOriginPx.x() + world.x() * m_pixelsPerUnit,
                   m_state.axisOriginPx.y() - world.y() * m_pixelsPerUnit);
}

QPointF CurveCanvas::screenToWorld(const QPointF &screen) const
{
    return QPointF((screen.x() - m_state.axisOriginPx.x()) / m_pixelsPerUnit,
                   (m_state.axisOriginPx.y() - screen.y()) / m_pixelsPerUnit);
}

QVector<double> CurveCanvas::generateKnots(const CurveData &curve) const
{
    const int nCtrl = curve.controlPoints.size();
    if (nCtrl < 2) {
        return {};
    }

    const int p = std::max(1, std::min(curve.degree, nCtrl - 1));
    const int n = nCtrl - 1;
    const int m = n + p + 1;

    QVector<double> knots;
    knots.resize(m + 1);

    if (curve.bSplineStyle == BSplineStyle::Uniform) {
        for (int i = 0; i <= m; ++i) {
            knots[i] = static_cast<double>(i);
        }
        return knots;
    }

    if (curve.bSplineStyle == BSplineStyle::OpenUniform) {
        for (int i = 0; i <= p; ++i) {
            knots[i] = 0.0;
            knots[m - i] = 1.0;
        }
        const int innerCount = m - 2 * p;
        for (int i = 1; i < innerCount; ++i) {
            knots[p + i] = static_cast<double>(i) / innerCount;
        }
        return knots;
    }

    if (curve.bSplineStyle == BSplineStyle::BezierCompatible) {
        for (int i = 0; i <= p; ++i) {
            knots[i] = 0.0;
            knots[m - i] = 1.0;
        }

        int idx = p + 1;
        const int segCount = std::max(1, (nCtrl - 1) / p);
        for (int seg = 1; seg < segCount; ++seg) {
            const double u = static_cast<double>(seg) / segCount;
            for (int rep = 0; rep < p && idx < m - p; ++rep) {
                knots[idx++] = u;
            }
        }
        while (idx < m - p) {
            knots[idx++] = 1.0;
        }
        return knots;
    }

    for (int i = 0; i <= p; ++i) {
        knots[i] = 0.0;
        knots[m - i] = 1.0;
    }
    const int innerCount = m - 2 * p;
    for (int i = 1; i < innerCount; ++i) {
        const double t = static_cast<double>(i) / innerCount;
        knots[p + i] = t * t;
    }
    return knots;
}

QVector<QPointF> CurveCanvas::sampleCurve(const CurveData &curve) const
{
    QVector<QPointF> sampled;
    if (curve.controlPoints.size() < 2) {
        return sampled;
    }

    const int pointCount = static_cast<int>(curve.controlPoints.size());
    const int stepCount = std::max(24, pointCount * 24);

    if (curve.type == CurveType::Bezier) {
        sampled.reserve(stepCount + 1);
        for (int i = 0; i <= stepCount; ++i) {
            const double t = static_cast<double>(i) / stepCount;
            sampled.push_back(evaluateBezier(curve, t));
        }
        return sampled;
    }

    CurveData tmp = curve;
    ensureWeightsAndKnots(tmp);
    if (tmp.knots.isEmpty()) {
        return sampled;
    }

    const int ctrlCount = static_cast<int>(tmp.controlPoints.size());
    const int p = std::max(1, std::min(tmp.degree, ctrlCount - 1));
    const double uStart = tmp.knots[p];
    const double uEnd = tmp.knots[tmp.knots.size() - p - 1];
    if (uEnd <= uStart) {
        return sampled;
    }

    sampled.reserve(stepCount + 1);
    for (int i = 0; i <= stepCount; ++i) {
        const double u = uStart + (uEnd - uStart) * (static_cast<double>(i) / stepCount);
        if (tmp.type == CurveType::BSpline) {
            sampled.push_back(evaluateBSpline(tmp, u));
        } else {
            sampled.push_back(evaluateNurbs(tmp, u));
        }
    }
    return sampled;
}

QPointF CurveCanvas::evaluateBezier(const CurveData &curve, double t) const
{
    QVector<QPointF> temp = curve.controlPoints;
    const int n = temp.size();
    for (int r = 1; r < n; ++r) {
        for (int i = 0; i < n - r; ++i) {
            temp[i] = (1.0 - t) * temp[i] + t * temp[i + 1];
        }
    }
    return temp[0];
}

QPointF CurveCanvas::evaluateBSpline(const CurveData &curve, double u) const
{
    const int nCtrl = curve.controlPoints.size();
    const int p = std::max(1, std::min(curve.degree, nCtrl - 1));
    QVector<double> N = basisVector(p, curve.knots, u);

    QPointF result(0.0, 0.0);
    for (int i = 0; i < nCtrl && i < N.size(); ++i) {
        result += curve.controlPoints[i] * N[i];
    }
    return result;
}

QPointF CurveCanvas::evaluateNurbs(const CurveData &curve, double u) const
{
    const int nCtrl = curve.controlPoints.size();
    const int p = std::max(1, std::min(curve.degree, nCtrl - 1));
    QVector<double> N = basisVector(p, curve.knots, u);

    QPointF numerator(0.0, 0.0);
    double denom = 0.0;

    for (int i = 0; i < nCtrl && i < N.size(); ++i) {
        const double w = (i < curve.weights.size()) ? curve.weights[i] : 1.0;
        const double coeff = N[i] * w;
        numerator += curve.controlPoints[i] * coeff;
        denom += coeff;
    }

    if (std::abs(denom) < 1e-9) {
        return numerator;
    }

    return numerator / denom;
}

QVector<double> CurveCanvas::basisVector(int degree, const QVector<double> &knots, double u) const
{
    if (knots.size() < 2) {
        return {};
    }

    const int nCtrl = knots.size() - degree - 1;
    if (nCtrl <= 0) {
        return {};
    }

    QVector<double> N(nCtrl, 0.0);

    for (int i = 0; i < nCtrl; ++i) {
        if ((u >= knots[i] && u < knots[i + 1]) ||
            (std::abs(u - knots.last()) < 1e-9 && i == nCtrl - 1)) {
            N[i] = 1.0;
        }
    }

    for (int d = 1; d <= degree; ++d) {
        QVector<double> next(nCtrl, 0.0);
        for (int i = 0; i < nCtrl; ++i) {
            double left = 0.0;
            double right = 0.0;

            const double leftDen = knots[i + d] - knots[i];
            if (leftDen > 1e-12) {
                left = ((u - knots[i]) / leftDen) * N[i];
            }

            if (i + 1 < nCtrl) {
                const double rightDen = knots[i + d + 1] - knots[i + 1];
                if (rightDen > 1e-12) {
                    right = ((knots[i + d + 1] - u) / rightDen) * N[i + 1];
                }
            }

            next[i] = left + right;
        }
        N = next;
    }

    return N;
}

bool CurveCanvas::hitControlPoint(const QPointF &screenPos, int *curveIdx, int *pointIdx) const
{
    const double radius = 9.0;

    for (int i = m_state.curves.size() - 1; i >= 0; --i) {
        const CurveData &curve = m_state.curves[i];
        for (int p = 0; p < curve.controlPoints.size(); ++p) {
            if (QLineF(worldToScreen(curve.controlPoints[p]), screenPos).length() <= radius) {
                if (curveIdx) {
                    *curveIdx = i;
                }
                if (pointIdx) {
                    *pointIdx = p;
                }
                return true;
            }
        }
    }

    return false;
}

int CurveCanvas::hitCurve(const QPointF &screenPos) const
{
    for (int i = m_state.curves.size() - 1; i >= 0; --i) {
        CurveData curve = m_state.curves[i];
        ensureWeightsAndKnots(curve);
        const QVector<QPointF> sampled = sampleCurve(curve);

        for (const QPointF &worldPt : sampled) {
            if (QLineF(worldToScreen(worldPt), screenPos).length() <= 7.0) {
                return i;
            }
        }
    }
    return -1;
}

bool CurveCanvas::validCurveIndex(int idx) const
{
    return idx >= 0 && idx < m_state.curves.size();
}

void CurveCanvas::emitStateSignals()
{
    emit curvesChanged(m_state.curves, m_state.selectedCurves, m_state.activeCurve);

    double px = 0.0, py = 0.0;
    if (validCurveIndex(m_state.activeCurve) && m_state.activePoint >= 0) {
        const CurveData &c = m_state.curves[m_state.activeCurve];
        if (m_state.activePoint < c.controlPoints.size()) {
            px = c.controlPoints[m_state.activePoint].x();
            py = c.controlPoints[m_state.activePoint].y();
        }
    }
    emit selectionChanged(m_state.activeCurve, m_state.activePoint, selectedPointWeight(), px, py);
}

void CurveCanvas::commitState(const QString &description, const EditorState &beforeState)
{
    if (stateEquals(beforeState, m_state)) {
        emitStateSignals();
        update();
        return;
    }

    if (m_undoStack) {
        m_undoStack->push(new StateCommand(this, beforeState, m_state, description));
    } else {
        emitStateSignals();
        update();
    }
}

bool CurveCanvas::stateEquals(const EditorState &lhs, const EditorState &rhs) const
{
    if (lhs.activeCurve != rhs.activeCurve ||
        lhs.activePoint != rhs.activePoint ||
        lhs.selectedCurves != rhs.selectedCurves) {
        return false;
    }

    if (QLineF(lhs.axisOriginPx, rhs.axisOriginPx).length() > 1e-6) {
        return false;
    }

    if (lhs.curves.size() != rhs.curves.size()) {
        return false;
    }

    auto colorEq = [](const QColor &a, const QColor &b) {
        return a.rgba() == b.rgba();
    };

    for (int i = 0; i < lhs.curves.size(); ++i) {
        const CurveData &a = lhs.curves[i];
        const CurveData &b = rhs.curves[i];
        if (a.id != b.id || a.name != b.name || a.type != b.type ||
            a.bSplineStyle != b.bSplineStyle || a.degree != b.degree ||
            a.controlPoints.size() != b.controlPoints.size() ||
            a.weights.size() != b.weights.size() ||
            a.knots.size() != b.knots.size()) {
            return false;
        }

        if (!colorEq(a.style.curveColor, b.style.curveColor) ||
            !colorEq(a.style.polygonColor, b.style.polygonColor) ||
            !colorEq(a.style.pointColor, b.style.pointColor) ||
            a.style.curvePenStyle != b.style.curvePenStyle ||
            a.style.polygonPenStyle != b.style.polygonPenStyle ||
            a.style.showPolygon != b.style.showPolygon ||
            a.style.showPoints  != b.style.showPoints) {
            return false;
        }

        for (int p = 0; p < a.controlPoints.size(); ++p) {
            if (QLineF(a.controlPoints[p], b.controlPoints[p]).length() > 1e-8) {
                return false;
            }
        }
        for (int w = 0; w < a.weights.size(); ++w) {
            if (std::abs(a.weights[w] - b.weights[w]) > 1e-10) {
                return false;
            }
        }
        for (int k = 0; k < a.knots.size(); ++k) {
            if (std::abs(a.knots[k] - b.knots[k]) > 1e-10) {
                return false;
            }
        }
    }

    return true;
}

void CurveCanvas::ensureWeightsAndKnots(CurveData &curve) const
{
    if (curve.controlPoints.isEmpty()) {
        curve.weights.clear();
        curve.knots.clear();
        return;
    }

    const int controlPointCount = static_cast<int>(curve.controlPoints.size());
    if (curve.degree >= controlPointCount) {
        curve.degree = std::max(1, controlPointCount - 1);
    }

    if (curve.weights.size() != curve.controlPoints.size()) {
        curve.weights.fill(1.0, curve.controlPoints.size());
    }

    if (curve.type == CurveType::Bezier) {
        curve.knots.clear();
    } else {
        curve.knots = generateKnots(curve);
    }
}

QVector<int> CurveCanvas::normalizedSelection(const QVector<int> &indices) const
{
    QSet<int> unique;
    for (int idx : indices) {
        if (validCurveIndex(idx)) {
            unique.insert(idx);
        }
    }

    QVector<int> out;
    out.reserve(unique.size());
    for (int idx : unique) {
        out.push_back(idx);
    }
    std::sort(out.begin(), out.end());
    return out;
}

void CurveCanvas::renderScene(QPainter &painter,
                              int widthPx,
                              int heightPx,
                              const QPointF &axisOriginPx,
                              double pixelsPerUnit,
                              bool withBackground) const
{
    auto w2s = [&](const QPointF &world) -> QPointF {
        return QPointF(axisOriginPx.x() + world.x() * pixelsPerUnit,
                       axisOriginPx.y() - world.y() * pixelsPerUnit);
    };

    if (withBackground) {
        painter.fillRect(QRectF(0, 0, widthPx, heightPx), Qt::white);
        painter.setPen(QPen(QColor(235, 235, 235), std::max(0.5, pixelsPerUnit / 40.0)));
        for (double x = axisOriginPx.x(); x <= widthPx; x += pixelsPerUnit)
            painter.drawLine(QPointF(x, 0), QPointF(x, heightPx));
        for (double x = axisOriginPx.x(); x >= 0; x -= pixelsPerUnit)
            painter.drawLine(QPointF(x, 0), QPointF(x, heightPx));
        for (double y = axisOriginPx.y(); y <= heightPx; y += pixelsPerUnit)
            painter.drawLine(QPointF(0, y), QPointF(widthPx, y));
        for (double y = axisOriginPx.y(); y >= 0; y -= pixelsPerUnit)
            painter.drawLine(QPointF(0, y), QPointF(widthPx, y));

        painter.setPen(QPen(QColor(80, 80, 80), 1.5 * std::max(0.5, pixelsPerUnit / 40.0)));
        painter.drawLine(QPointF(0, axisOriginPx.y()), QPointF(widthPx, axisOriginPx.y()));
        painter.drawLine(QPointF(axisOriginPx.x(), 0), QPointF(axisOriginPx.x(), heightPx));
        painter.drawEllipse(axisOriginPx,
                            4 * std::max(0.5, pixelsPerUnit / 40.0),
                            4 * std::max(0.5, pixelsPerUnit / 40.0));
    }

    const double scaleFactor = std::max(0.5, pixelsPerUnit / 40.0);
    for (int i = 0; i < m_state.curves.size(); ++i) {
        CurveData curve = m_state.curves[i];
        ensureWeightsAndKnots(curve);
        const bool isSelectedCurve = m_state.selectedCurves.contains(i);

        if (curve.style.showPolygon && curve.controlPoints.size() >= 2) {
            QPainterPath poly;
            poly.moveTo(w2s(curve.controlPoints[0]));
            for (int p = 1; p < curve.controlPoints.size(); ++p)
                poly.lineTo(w2s(curve.controlPoints[p]));
            painter.setPen(QPen(curve.style.polygonColor,
                                (isSelectedCurve ? 2.2 : 1.3) * scaleFactor,
                                curve.style.polygonPenStyle));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(poly);
        }

        const QVector<QPointF> sampled = sampleCurve(curve);
        if (sampled.size() >= 2) {
            QPainterPath path;
            path.moveTo(w2s(sampled[0]));
            for (int s = 1; s < sampled.size(); ++s)
                path.lineTo(w2s(sampled[s]));
            painter.setPen(QPen(curve.style.curveColor,
                                (isSelectedCurve ? 2.8 : 2.0) * scaleFactor,
                                curve.style.curvePenStyle));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(path);
        }

        if (curve.style.showPoints) {
            for (int p = 0; p < curve.controlPoints.size(); ++p) {
                const QPointF ptScreen = w2s(curve.controlPoints[p]);
                const bool isActivePoint = (i == m_state.activeCurve && p == m_state.activePoint);
                const qreal radius = (isActivePoint ? 6.5 : 5.0) * scaleFactor;

                painter.setPen(QPen(isActivePoint ? Qt::yellow : Qt::black,
                                    (isActivePoint ? 2.0 : 1.0) * scaleFactor));
                painter.setBrush(curve.style.pointColor);
                painter.drawEllipse(ptScreen, radius, radius);

                if (curve.type == CurveType::NURBS && p < curve.weights.size()) {
                    painter.setPen(QPen(QColor(60, 60, 60), std::max(0.8, scaleFactor)));
                    painter.drawText(ptScreen + QPointF(6 * scaleFactor, -6 * scaleFactor),
                                     QString::number(curve.weights[p], 'f', 2));
                }
            }
        }
    }
}
