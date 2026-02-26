#include "GraphicsViewEdit.h"

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <QLineF>
#include <QPainter>
#include <QApplication>
#include <QScrollBar>

#define DEBUG true
#define DISTANCE_THRESHOLD 2

GraphicsViewEdit::GraphicsViewEdit(QGraphicsScene* scene, QWidget* parent, ImageTools* currentTool) : QGraphicsView(scene, parent) {
    this->currentTool = currentTool;
    this->setRenderHint(QPainter::Antialiasing);
    this->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    this->setFocusPolicy(Qt::StrongFocus);
}

void GraphicsViewEdit::setHistories(std::stack<History*>* undo, std::stack<History*>* redo) {
    this->undoHistory = undo;
    this->redoHistory = redo;
}

void GraphicsViewEdit::clearSelection() {
    this->selection.clear();
}

void GraphicsViewEdit::selectPoint(QGraphicsEllipseItem* point, Polygon* owner) {
    selectedPoints[point] = owner;
    point->setPen(QPen(Qt::blue));
    point->update();
}

void GraphicsViewEdit::deselectAllPoints() {
    for (auto& [point, poly] : selectedPoints) {
        point->setPen(QPen(Qt::white));
        point->update();
    }
    selectedPoints.clear();
}

void GraphicsViewEdit::wheelEvent(QWheelEvent* event) {
    const double scaleFactor = 1.15;
    
    if (event->angleDelta().y() > 0) {
        scale(scaleFactor, scaleFactor);
    } else {
        scale(1.0 / scaleFactor, 1.0 / scaleFactor);
    }
}

void GraphicsViewEdit::mousePressEvent(QMouseEvent* event) {
    QPointF scenePos = mapToScene(event->pos());

    if ((*this->currentTool == ImageTools::HAND && event->button() == Qt::LeftButton) ||
        event->button() == Qt::MiddleButton) {
        // PAN
        this->isPanning = true;
        this->lastPanPoint = event->pos();
        this->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    switch (*this->currentTool) {
        case ImageTools::ZOOM: {
            if (event->button() != Qt::LeftButton) return;
            this->isZooming = true;
            this->lastPanPoint = event->pos();

            QPen pen(Qt::red);
            pen.setWidth(2);
            pen.setCosmetic(true);
            pen.setStyle(Qt::DashLine);

            this->startPos = scenePos;
            this->zoomRect = this->scene()->addRect(QRectF(scenePos, scenePos), pen, QBrush(QColor(255, 0, 0, 50)));
            this->zoomRect->setZValue(100);
            event->accept();
            return;
        }
        case ImageTools::ADD_POINT: {
            Polygon* poly;
            int index = -1;
            if (this->selection.size() > 1) return;
            else if (this->selection.size() == 1) {
                poly = this->selection.at(0);
                if (poly->isClosedPolygon()) {              // ADD POINT BETWEEN
                    if (event->button() != Qt::LeftButton) return;
                    index = poly->insertPointBetween(scenePos);
                } else {                                    // ADD POINT TO END
                    if (event->button() == Qt::LeftButton) index = poly->addPoint(scenePos);
                    else if (event->button() == Qt::RightButton && poly->getNumPoints() > 2) {
                        index = poly->addPoint(poly->getPoint(0));
                        scenePos = poly->getPoint(0);
                    }
                }
            } else {                                        // CREATE & ADD POINT TO POLYGON
                if (event->button() != Qt::LeftButton) return;

                poly = new Polygon(this->scene());
                poly->setSelected(true);
                index = poly->addPoint(scenePos);
                this->selection.push_back(poly);
                this->scene()->addItem(poly);
            }
            // ADD to UNDO STACK
            if (poly && index >= 0) {
                undoHistory->push(new DeletePoint(index, scenePos, poly));
                while (!this->redoHistory->empty()) this->redoHistory->pop();
            }
            return;
        }
        case ImageTools::DELETE_POLYGON: {
            for (Polygon* p : this->selection) p->setSelected(false);
            this->selection.clear();
            QGraphicsItem* item = scene()->itemAt(scenePos, transform());
        
            Polygon* poly = dynamic_cast<Polygon*>(item);
            if (!poly) return;

            this->scene()->removeItem(poly);
            this->undoHistory->push(new AddPolygon(poly, scene()));
            while (!this->redoHistory->empty()) this->redoHistory->pop();
            return;
        }
        case ImageTools::SELECT_POLYGON: {
            for (Polygon* p : this->selection) p->setSelected(false);
            this->selection.clear();
            QGraphicsItem* item = scene()->itemAt(scenePos, transform());
            Polygon* poly = dynamic_cast<Polygon*>(item);
            if (!poly) return;
            poly->setSelected(true);
            this->selection.push_back(poly);
            return;
        }
        case ImageTools::SELECT_POINT: {
            auto hit = this->getClosestPoint(scenePos, DISTANCE_THRESHOLD);
            deselectAllPoints();
            if (hit.valid()) selectPoint(hit.item, hit.owner);
            return;
        }
        case ImageTools::SELECT_RECT: {
            if (event->button() != Qt::LeftButton) return;

            this->boxSelect = true;
            this->lastPanPoint = event->pos();

            QPen pen(Qt::blue);
            pen.setWidth(1);
            pen.setCosmetic(true);

            this->startPos = scenePos;
            this->zoomRect = this->scene()->addRect(QRectF(scenePos, scenePos), pen, QBrush(QColor(0, 0, 255, 50)));
            this->zoomRect->setZValue(100);

            event->accept();
            return;
        }
        case ImageTools::DELETE_POINT: {
            deselectAllPoints();

            auto hit = this->getClosestPoint(scenePos, DISTANCE_THRESHOLD);
            if (!hit.valid()) return;

            QPointF closestCenter = hit.item->sceneBoundingRect().center();
            std::vector<QPointF> points = hit.owner->getPoints();

            for (int i = 0; i < (int)points.size(); i++) {
                qreal dx = points.at(i).x() - closestCenter.x();
                qreal dy = points.at(i).y() - closestCenter.y();

                if (dx * dx + dy * dy < 1e-6) {
                    bool isClosingPoint = (i == 0 || i == (int)points.size() - 1);
                    if (isClosingPoint) {
                        hit.owner->removePoint((int)points.size() - 1);
                        hit.owner->removePoint(0);
                        if (hit.owner->getNumPoints() > 0)
                            hit.owner->addPoint(hit.owner->getPoint(0));
                    } else {
                        hit.owner->removePoint(i);
                    }
                    return;
                }
            }
            return;
        }
        case ImageTools::COMBINE_POINTS: {
            auto hit = this->getClosestPoint(scenePos, DISTANCE_THRESHOLD);
            Polygon* closestPoly = hit.owner;
            QGraphicsEllipseItem* closest = hit.item;

            // Grab the previously selected point (if exactly one) before deselecting
            QGraphicsEllipseItem* previousPoint = selectedPoints.size() == 1
                ? selectedPoints.begin()->first
                : nullptr;

            deselectAllPoints();

            if (previousPoint && closest && closest != previousPoint) {
                // Two different points — combine them
                QPolygonF oldPoints = closestPoly->getPoly();

                QPointF point1 = previousPoint->sceneBoundingRect().center();
                QPointF point2 = closest->sceneBoundingRect().center();

                std::vector<QPointF> polyPoints = closestPoly->getPoints();

                QRectF bounds = closestPoly->boundingRect();
                int margin = 10;
                int width = bounds.width() + 2 * margin;
                int height = bounds.height() + 2 * margin;

                cv::Mat mask = cv::Mat::zeros(height, width, CV_8UC1);

                std::vector<cv::Point> cvPoints;
                for (const QPointF& pt : polyPoints) {
                    int x = (pt.x() - bounds.left()) + margin;
                    int y = (pt.y() - bounds.top()) + margin;
                    cvPoints.push_back(cv::Point(x, y));
                }

                std::vector<std::vector<cv::Point>> contours = {cvPoints};
                cv::fillPoly(mask, contours, cv::Scalar(255));

                cv::Point pt1((point1.x() - bounds.left()) + margin,
                            (point1.y() - bounds.top()) + margin);
                cv::Point pt2((point2.x() - bounds.left()) + margin,
                            (point2.y() - bounds.top()) + margin);
                cv::line(mask, pt1, pt2, cv::Scalar(255), 2);

                std::vector<std::vector<cv::Point>> newContours;
                cv::findContours(mask, newContours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

                if (newContours.empty()) return;

                auto largest = std::max_element(newContours.begin(), newContours.end(),
                    [](const std::vector<cv::Point>& a, const std::vector<cv::Point>& b) {
                        return cv::contourArea(a) < cv::contourArea(b);
                    });

                closestPoly->clearPoints();
                for (const cv::Point& pt : *largest) {
                    QPointF worldPt(pt.x - margin + bounds.left(),
                                pt.y - margin + bounds.top());
                    closestPoly->addPoint(worldPt);
                }

                if (!largest->empty()) {
                    QPointF firstPt((*largest)[0].x - margin + bounds.left(),
                                (*largest)[0].y - margin + bounds.top());
                    closestPoly->addPoint(firstPt);
                }

                ClosePolygon* history = new ClosePolygon(closestPoly, oldPoints);
                history->setInverse(new UnclosePolygon(closestPoly, closestPoly->getPoly(), history));
                this->undoHistory->push(history);

                return;
            }

            // Select the clicked point
            if (closest) selectPoint(closest, closestPoly);

            return;
        }
    }

    QGraphicsView::mousePressEvent(event);
}

void GraphicsViewEdit::mouseMoveEvent(QMouseEvent* event) {
    if (this->isPanning) {
        QPoint delta = event->pos() - lastPanPoint;
        lastPanPoint = event->pos();
        
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        
        event->accept();
        return;
    } else if (this->isZooming || this->boxSelect) {
        if (this->zoomRect) {
            QRectF rect = QRectF(startPos, mapToScene(event->pos()));
            this->zoomRect->setRect(rect);
        }
    }
    
    QGraphicsView::mouseMoveEvent(event);
}

void GraphicsViewEdit::mouseReleaseEvent(QMouseEvent* event) {
    if (this->isPanning) {
        this->isPanning = false;
        this->updateCursor();
        event->accept();
        return;
    } else if (this->isZooming) {
        this->isZooming = false;

        if (this->zoomRect) {
            delete zoomRect;
            zoomRect = nullptr;
        }

        QPointF pos = mapToScene(event->pos());
        QRectF zoom = QRectF(this->startPos, pos).normalized();
        this->fitInView(zoom, Qt::KeepAspectRatio);
    } else if (this->boxSelect) {
        this->boxSelect = false;

        if (this->zoomRect) {
            QRectF selectionRect = zoomRect->rect();
            auto items = zoomRect->collidingItems();

            // First pass: collect polygons into selection
            for (QGraphicsItem* item : items) {
                if (auto poly = qgraphicsitem_cast<Polygon*>(item)) {
                    this->selection.push_back(poly);
                    poly->setSelected(true);
                }
            }

            // Second pass: iterate selection directly rather than relying on
            // collidingItems() — point items are children of Polygon and may
            // not appear in the colliding list at all
            for (Polygon* poly : this->selection) {
                for (QGraphicsEllipseItem* point : poly->getPointItems()) {
                    QPointF center = point->sceneBoundingRect().center();
                    if (selectionRect.contains(center)) {
                        selectPoint(point, poly);
                    }
                }
            }

            delete zoomRect;
            zoomRect = nullptr;
        }
    }
    
    QGraphicsView::mouseReleaseEvent(event);
}

void GraphicsViewEdit::updateCursor() {
    switch (*this->currentTool) {
        case ImageTools::HAND:
            setCursor(Qt::OpenHandCursor);
            break;
        case ImageTools::ZOOM:
            setCursor(Qt::CrossCursor);
            break;
        case ImageTools::ADD_POINT:
        case ImageTools::ADD_POINTS_FOLLOW:
        case ImageTools::DELETE_POINT:
        case ImageTools::DELETE_POLYGON:
        case ImageTools::SELECT_RECT:
        case ImageTools::SELECT_LASSO:
            setCursor(Qt::CrossCursor);
            break;
        case ImageTools::MOVE_POINT:
            setCursor(Qt::SizeAllCursor);
            break;
        case ImageTools::SELECT_POINT:
        case ImageTools::SELECT_POLYGON:
            setCursor(Qt::ArrowCursor);
            break;
        default:
            setCursor(Qt::ArrowCursor);
    }
}

void GraphicsViewEdit::keyPressEvent(QKeyEvent* event) {
    switch (event->key()) {
        case Qt::Key_Delete: {
            std::vector<std::pair<QPointF, Polygon*>> toRemove;
            for (auto& [point, poly] : selectedPoints)
                toRemove.push_back({ point->sceneBoundingRect().center(), poly });
            deselectAllPoints();

            std::vector<Polygon*> toDelete;

            for (auto& [center, poly] : toRemove) {
                std::vector<QPointF> points = poly->getPoints();
                for (int i = 0; i < (int)points.size(); i++) {
                    qreal dx = points[i].x() - center.x();
                    qreal dy = points[i].y() - center.y();
                    if (dx*dx + dy*dy < 1e-4) {
                        poly->removePoint(i);
                        if (poly->getNumPoints() == 0) toDelete.push_back(poly);
                        break;
                    }
                }
            }

            for (Polygon* poly : toDelete) {
                // Snapshot the polygon's current state into a Restore entry
                // Restore will delete current and re-add poly on undo
                this->undoHistory->push(new Restore(poly, poly->getPoly(), this->scene()));
                while (!this->redoHistory->empty()) this->redoHistory->pop();
                this->scene()->removeItem(poly);
                this->selection.erase(
                    std::remove(this->selection.begin(), this->selection.end(), poly),
                    this->selection.end()
                );
                // Do NOT delete poly — Restore owns it now
            }

            break;
        }
        case Qt::Key_Escape:
            for (Polygon* poly : this->selection) poly->setSelected(false);
            this->selection.clear();
            deselectAllPoints();
            break;
        default:
            QGraphicsView::keyPressEvent(event);
            break;
    }
}

PointHit GraphicsViewEdit::getClosestPoint(const QPointF& pos, qreal threshold) const {
    if (selection.empty()) return {};

    PointHit best;
    qreal bestDist = threshold * threshold;

    for (Polygon* poly : selection) {
        for (QGraphicsEllipseItem* point : poly->getPointItems()) {
            QPointF center = point->sceneBoundingRect().center();
            qreal dx = pos.x() - center.x();
            qreal dy = pos.y() - center.y();
            qreal distSquared = dx*dx + dy*dy;
            if (distSquared < bestDist) {
                bestDist = distSquared;
                best.item = point;
                best.owner = poly;
            }
        }
    }

    return best;
}