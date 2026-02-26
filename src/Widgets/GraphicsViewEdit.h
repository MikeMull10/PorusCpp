#pragma once

#include "Polygon.h"
#include "HistoryOptions.h"
class ImageEditor;

#include <QGraphicsView>
#include <QWheelEvent>
#include <stack>

enum class ImageTools {
    NONE,
    HAND,
    ZOOM,
    ADD_POINT,
    DELETE_POINT,
    MOVE_POINT,
    SELECT_POINT,
    SELECT_POLYGON,
    SELECT_RECT,
    SELECT_LASSO,
    COMBINE_POINTS,
    ADD_POINTS_FOLLOW,
    DELETE_POLYGON
};

struct PointHit {
    QGraphicsEllipseItem* item = nullptr;
    Polygon* owner = nullptr;
    bool valid() const { return item != nullptr && owner != nullptr; }
};

class GraphicsViewEdit : public QGraphicsView {
    Q_OBJECT

    // ZOOMING & PANNING
    bool isPanning{ false };
    bool isZooming{ false };
    QPointF startPos;
    QPoint lastPanPoint;
    QGraphicsRectItem* zoomRect{ nullptr };

    // SELECTING
    bool boxSelect{ false };

    // Tool and Selected Pore(s)
    ImageTools* currentTool{ nullptr };
    std::vector<Polygon*> selection;
    std::map<QGraphicsEllipseItem*, Polygon*> selectedPoints;

    // Allow Undo & Redo
    std::stack<History*>* undoHistory;
    std::stack<History*>* redoHistory;
    
public:
    explicit GraphicsViewEdit(QGraphicsScene* scene, QWidget* parent = nullptr, ImageTools* currentTool = nullptr);
    void setHistories(std::stack<History*>* undo, std::stack<History*>* redo);
    void setPolygons(std::vector<Polygon*>*);
    void clearSelection();
    void updateCursor();

    void selectPoint(QGraphicsEllipseItem* point, Polygon* owner);
    void deselectAllPoints();

    PointHit getClosestPoint(const QPointF& pos, qreal threshold) const;

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
};