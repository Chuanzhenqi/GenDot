#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "curvecanvas.h"

#include <QMainWindow>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QListWidget;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QUndoStack;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void setupUi();
    void setupConnections();

    QWidget *makeSectionWidget(const QString &title, QWidget *content);

    void refreshCurveList(const QVector<CurveData> &curves,
                          const QVector<int> &selectedIndices,
                          int activeCurve);

    CurveType curveTypeFromCombo(QComboBox *combo) const;
    Qt::PenStyle penStyleFromCombo(QComboBox *combo) const;

    CurveCanvas *m_canvas = nullptr;
    QUndoStack *m_undoStack = nullptr;

    // --- Mode & Curve Creation ---
    QComboBox *m_modeCombo = nullptr;
    QComboBox *m_curveTypeCombo = nullptr;
    QComboBox *m_bSplineStyleCombo = nullptr;
    QSpinBox  *m_newCurveDegSpin = nullptr;
    QPushButton *m_newCurveBtn = nullptr;

    // --- Curve List ---
    QListWidget *m_curveList = nullptr;
    QPushButton *m_deleteCurveBtn = nullptr;

    // --- Convert ---
    QComboBox *m_convertTypeCombo = nullptr;
    QPushButton *m_convertBtn = nullptr;

    // --- Active Curve Properties ---
    QSpinBox  *m_activeDegSpin = nullptr;
    QCheckBox *m_showPolygonCheck = nullptr;
    QCheckBox *m_showPointsCheck  = nullptr;

    // --- Active Point Properties ---
    QPushButton *m_deletePointBtn = nullptr;
    QDoubleSpinBox *m_pointXSpin = nullptr;
    QDoubleSpinBox *m_pointYSpin = nullptr;
    QDoubleSpinBox *m_weightSpin = nullptr;

    // --- Style ---
    QPushButton *m_curveColorBtn = nullptr;
    QPushButton *m_polygonColorBtn = nullptr;
    QPushButton *m_pointColorBtn = nullptr;
    QComboBox *m_curvePenCombo = nullptr;
    QComboBox *m_polygonPenCombo = nullptr;

    // --- Export ---
    QPushButton *m_importJsonBtn = nullptr;
    QPushButton *m_exportJsonBtn = nullptr;
    QPushButton *m_exportImageBtn = nullptr;

    QLabel *m_hintLabel = nullptr;
};

#endif // MAINWINDOW_H

