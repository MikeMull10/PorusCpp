#pragma once

#include "ActionHistory.h"
#include "Polygon.h"
#include <QGraphicsScene>
#include <QPointF>

class AddPoint : public History {
    int index;
    QPointF point;
    Polygon* poly;

public:
    AddPoint(int index, const QPointF &point, Polygon *polygon);
    void doAction();
    History* getInverse();
};

class DeletePoint : public History {
    int index;
    QPointF point;
    Polygon* poly;

public:
    DeletePoint(int index, const QPointF &point, Polygon *polygon);
    void doAction();
    History* getInverse();
};

class AddPolygon : public History {
    Polygon* poly;
    QGraphicsScene* scene;

public:
    AddPolygon(Polygon *polygon, QGraphicsScene* scene);
    void doAction();
    History* getInverse();
};

class DeletePolygon : public History {
    Polygon* poly;
    QGraphicsScene* scene;

public:
    DeletePolygon(Polygon *polygon, QGraphicsScene* scene);
    void doAction();
    History* getInverse();
};

class ClosePolygon : public History {
    Polygon* poly;
    QPolygonF points;
    mutable History* inverse;

public:
    ClosePolygon(Polygon *polygon, const QPolygonF& points);
    void doAction();
    void setInverse(History*);
    History* getInverse();
};

class UnclosePolygon : public History {
    Polygon* poly;
    QPolygonF points;
    mutable History* inverse;

public:
    UnclosePolygon(Polygon *polygon, const QPolygonF& points, History* inv);
    void doAction();
    History* getInverse();
};

class CompositeHistory : public History {
public:
    void add(History*);
    void doAction() override;
    History* getInverse() override;

private:
    std::vector<History*> actions;
};

class Restore : public History {
private:
    Polygon* poly;
    Polygon* current;
    QPolygonF oldPoints;
    QGraphicsScene* scene;

public:
    Restore(Polygon* currentPtr, QPolygonF oldPoints, QGraphicsScene* scene);

    void doAction() override;
    History* getInverse() override;
};