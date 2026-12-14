#pragma once
#include <QtWidgets>

namespace Art {
enum Glyph {
    Orbit,
    Books,
    Bookmark,
    Saved,
    Clock,
    Star,
    Folder,
    Refresh,
    Sliders,
    Search,
    ZoomIn,
    ZoomOut,
    Target,
    Play,
    Pause,
    Back,
    Forward,
    Up,
    Down,
    Close,
    Grid,
    Rows,
    Expand,
    Shrink,
    Open,
    Obsidian,
    Copy,
    More,
    Hide,
    Maximize,
    Restore,
    Eye,
    Clear,
    Home,
    Text,
    Check,
    Sort,
    Menu
};
QColor accent(int topic);
QColor alpha(QColor color, int opacity);
QFont font(int px, int weight = QFont::Normal, bool mono = false);
void glyph(QPainter &p, QRectF rect, Glyph symbol, QColor color);
QIcon icon(Glyph symbol, QColor color = QColor("#bcc8e6"));
QIcon logo();
QPushButton *tool(Glyph symbol, const QString &hint, int size = 34);
void glow(QPainter &p, QPointF point, double radius, QColor color);
void planet(QPainter &p, QPointF pos, double radius, int topic, bool active = false, double time = 0);
void blackHole(QPainter &p, QPointF center, double radius, double time, double yaw, double pitch);
QPixmap sky(QSize size, int seed = 0);
constexpr double tau = 6.283185307179586;
} // namespace Art
