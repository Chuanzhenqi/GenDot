#ifndef CURVECANVAS_H
#define CURVECANVAS_H

#include <QColor>
#include <QPointF>
#include <QSet>
#include <QString>
#include <QVector>
#include <QWidget>

class QUndoStack;

enum class EditMode {
    AxisMove,
    Select,
    Draw
};

enum class CurveType {
    Bezier,
    BSpline,
    NURBS
};

enum class BSplineStyle {
    Uniform,
    OpenUniform,
    BezierCompatible,
    NonUniform
};

struct CurveStyle {
    QColor curveColor = QColor(200, 35, 35);
    QColor polygonColor = QColor(20, 110, 200);
    QColor pointColor = QColor(20, 20, 20);
    Qt::PenStyle curvePenStyle = Qt::SolidLine;
    Qt::PenStyle polygonPenStyle = Qt::DashLine;
    bool showPolygon = true;
    bool showPoints  = true;
};

struct CurveData {
    QString id;
    QString name;
    CurveType type = CurveType::Bezier;
    BSplineStyle bSplineStyle = BSplineStyle::OpenUniform;
    int degree = 3;
    QVector<QPointF> controlPoints;
    QVector<double> weights;
    QVector<double> knots;
    CurveStyle style;
};

struct EditorState {
    QVector<CurveData> curves;
    QVector<int> selectedCurves;
    int activeCurve = -1;
    int activePoint = -1;
    QPointF axisOriginPx;
};

class CurveCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit CurveCanvas(QWidget *parent = nullptr);

    void setUndoStack(QUndoStack *undoStack);

    void setMode(EditMode mode);
    void setPendingCurveType(CurveType type);
    void setPendingBSplineStyle(BSplineStyle style);

    const EditorState &currentState() const;
    void applyState(const EditorState &state);

    void addCurve();
    void setSelectedCurveIndices(const QVector<int> &indices);
    void deleteSelectedCurves();
    void convertSelectedCurves(CurveType targetType);

    void deleteActivePoint();
    void setSelectedPointWeight(double weight);
    double selectedPointWeight() const;

    void setActiveCurveDegree(int degree);
    int activeCurveDegree() const;

    void setActivePointX(double x);
    void setActivePointY(double y);

    bool exportCanvasImage(const QString &filePath,
                           int widthPx,
                           int heightPx,
                           bool withBackground,
                           const QPointF &centerWorld,
                           QString *error = nullptr) const;
    bool exportCanvasSvg(const QString &filePath,
                         int widthPx,
                         int heightPx,
                         bool withBackground,
                         const QPointF &centerWorld,
                         QString *error = nullptr) const;

    void setCurveColorForSelected(const QColor &color);
    void setPolygonColorForSelected(const QColor &color);
    void setPointColorForSelected(const QColor &color);
    void setCurvePenStyleForSelected(Qt::PenStyle style);
    void setPolygonPenStyleForSelected(Qt::PenStyle style);
    void setShowPolygonForSelected(bool show);
    void setShowPointsForSelected(bool show);

    bool exportCurvesToJson(const QString &filePath, const QVector<int> &indices, QString *error = nullptr) const;
    bool importCurvesFromJson(const QString &filePath, bool append, QString *error = nullptr);

    QPointF viewCenterWorld() const;

signals:
void curvesChanged(const QVector<CurveData> &curves, const QVector<int> &selectedIndices, int activeCurve);
void selectionChanged(int activeCurve, int activePoint, double pointWeight, double pointX, double pointY);
void modeChanged(EditMode mode);
void contextMenuRequested(int curveIdx, int pointIdx, const QPoint &screenPos);

protected:
void paintEvent(QPaintEvent *event) override;
void mousePressEvent(QMouseEvent *event) override;
void mouseMoveEvent(QMouseEvent *event) override;
void mouseReleaseEvent(QMouseEvent *event) override;
void keyPressEvent(QKeyEvent *event) override;
void wheelEvent(QWheelEvent *event) override;

private:
    class StateCommand;

    QPointF worldToScreen(const QPointF &world) const;
    QPointF screenToWorld(const QPointF &screen) const;

    QVector<double> generateKnots(const CurveData &curve) const;
    QVector<QPointF> sampleCurve(const CurveData &curve) const;

    QPointF evaluateBezier(const CurveData &curve, double t) const;
    QPointF evaluateBSpline(const CurveData &curve, double u) const;
    QPointF evaluateNurbs(const CurveData &curve, double u) const;

    QVector<double> basisVector(int degree, const QVector<double> &knots, double u) const;
    bool hitControlPoint(const QPointF &screenPos, int *curveIdx, int *pointIdx) const;
    int hitCurve(const QPointF &screenPos) const;

    bool validCurveIndex(int idx) const;
    void emitStateSignals();

    void commitState(const QString &description, const EditorState &beforeState);
    bool stateEquals(const EditorState &lhs, const EditorState &rhs) const;

    void ensureWeightsAndKnots(CurveData &curve) const;
    QVector<int> normalizedSelection(const QVector<int> &indices) const;
    void renderScene(QPainter &painter,
                     int widthPx,
                     int heightPx,
                     const QPointF &axisOriginPx,
                     double pixelsPerUnit,
                     bool withBackground) const;

    EditorState m_state;
    EditMode m_mode = EditMode::Draw;
    CurveType m_pendingCurveType = CurveType::Bezier;
    BSplineStyle m_pendingBSplineStyle = BSplineStyle::OpenUniform;

    QUndoStack *m_undoStack = nullptr;

    double m_pixelsPerUnit = 40.0;
    bool m_isDraggingPoint = false;
    bool m_isDraggingCurve = false;
    bool m_isDraggingAxis = false;
    bool m_isPanning = false;
    QPoint m_lastMousePos;

    // Select mode rubber-band
    bool m_isRubberBand = false;
    QPoint m_rubberBandOrigin;
    QRect m_rubberBandRect;

    EditorState m_dragStartState;

    static int s_curveCounter;
};

#endif // CURVECANVAS_H
