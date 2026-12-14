#pragma once
#include "art.h"
#include "library.h"
#include <functional>

// Planet IDs are indices into topics(), not rows of a filtered sidebar.
class TopicMap final : public QWidget {
public:
    explicit TopicMap(QWidget *parent = nullptr);
    void bind(const Library &library);
    void setLoading(bool loading);
    void resetView();
    void setPaused(bool paused);
    bool paused() const { return !motion; }
    std::function<void(QString)> navigate;
    std::function<void()> chooseFolder;
    std::function<void(bool)> motionChanged;

    QPointF centerPoint() const { return center; }
    QPointF labelPoint(int topic) const;
    int hit(QPointF point) const;
    bool layoutValid() const;

protected:
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void paintEvent(QPaintEvent *) override;

private:
    struct Node {
        int topic;
        QPointF pos;
        double radius, depth;
        QRectF label;
    };
    static constexpr int none = -2;
    static constexpr int core = -1;
    QVector<Node> nodes;
    QVector<int> counts;
    QStringList examples;
    int total = 0, stars = 0;
    bool loading = true, motion = true, dragging = false, moved = false, compact = false;
    int hot = none, pressed = none;
    QPoint origin, last;
    double yaw = .15, pitch = .72, zoom = 1, phase = 0;
    double orbit = 0, vertical = 0, coreRadius = 0;
    QPointF center;
    QTimer frame;
    QElapsedTimer elapsed;
    QPixmap sky;
    QWidget *controls;
    QPushButton *reset, *minus, *plus, *motionButton, *highlights, *folder;
    QLabel *scale;
    void setZoom(double z);
    void setHot(int id);
    void plan();
    void positionControls();
    void animate();
    void activate(int topic);
    QPointF project(double angle, double distance) const;
    void paintOrbits(QPainter &p);
    void paintLabels(QPainter &p);
    void paintInfo(QPainter &p);
};
