#include "HistoryOptions.h"

AddPoint::AddPoint(int index, const QPointF &point, Polygon *polygon) {
    this->index = index;
    this->point = point;
    this->poly  = polygon;
}

void AddPoint::doAction() {
    if (this->index > this->poly->getNumPoints() - 1) this->poly->addPoint(this->point);
    else this->poly->insertPoint(this->index, this->point);
}

History* AddPoint::getInverse() {
    return new DeletePoint(this->index, this->point, this->poly);
}

DeletePoint::DeletePoint(int index, const QPointF &point, Polygon *polygon) {
    this->index = index;
    this->point = point;
    this->poly  = polygon;
}

void DeletePoint::doAction() {
    this->poly->removePoint(this->index);
}

History* DeletePoint::getInverse() {
    return new AddPoint(this->index, this->point, this->poly);
}

AddPolygon::AddPolygon(Polygon* polygon, QGraphicsScene* scene) : poly(polygon), scene(scene) {}

void AddPolygon::doAction() {
    this->scene->addItem(this->poly);
}

History* AddPolygon::getInverse() {
    return new DeletePolygon(this->poly, this->scene);
}

DeletePolygon::DeletePolygon(Polygon* polygon, QGraphicsScene* scene) : poly(polygon), scene(scene) {}

void DeletePolygon::doAction() {
    this->scene->removeItem(this->poly);
}

History* DeletePolygon::getInverse() {
    return new AddPolygon(this->poly, this->scene);
}

ClosePolygon::ClosePolygon(Polygon* polygon, const QPolygonF& points) : poly(polygon), points(points) {}
void ClosePolygon::doAction() { this->poly->setPoints(this->points); }
void ClosePolygon::setInverse(History* inv) { this->inverse = inv; }
History* ClosePolygon::getInverse() { return this->inverse; }

UnclosePolygon::UnclosePolygon(Polygon* polygon, const QPolygonF& points, History* inverse) : poly(polygon), points(points), inverse(inverse) {}
void UnclosePolygon::doAction() { this->poly->setPoints(this->points); }
History* UnclosePolygon::getInverse() { return this->inverse; }

void CompositeHistory::add(History* history) {
    this->actions.push_back(history);
}

void CompositeHistory::doAction() {
    for (auto* history : this->actions) {
        history->doAction();
    }
}

History* CompositeHistory::getInverse() {
    CompositeHistory* inv = new CompositeHistory();
    // Reverse order so undo re-inserts in the right sequence
    for (int i = (int)actions.size() - 1; i >= 0; i--)
        inv->add(actions[i]->getInverse());
    return inv;
}

Restore::Restore(Polygon* currentPtr, QPolygonF oldPoints, QGraphicsScene* scene) 
    : current(currentPtr), oldPoints(oldPoints), scene(scene) {
    this->poly = new Polygon(this->scene);
    this->poly->setPoints(oldPoints);
}

void Restore::doAction() {
    qDebug() << "TRYING TO UNDO";
    if (this->current) {
        scene->removeItem(this->current);
        delete this->current;
    }
    scene->addItem(poly);
}

History* Restore::getInverse() {
    // Snapshot poly's current points NOW, before any future doAction deletes it
    return new Restore(this->poly, this->poly->getPoly(), this->scene);
}