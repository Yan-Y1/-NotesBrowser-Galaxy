#pragma once
#include "library.h"
#include "art.h"
#include <functional>

class ResultModel final : public QAbstractListModel {
public:
    ResultModel(const Library &library, const ReadingState &state, QObject *parent);
    const Library &lib;
    const ReadingState &reading;
    QVector<Result> results;
    QStringList terms;
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &, int role) const override;
    int id(int row) const;
    int rowOf(int id) const;
    void apply(const Query &query);
    void changed(int id);
};

class ResultView final : public QListView {
public:
    ResultView(const Library &library, const ReadingState &reading);
    ResultModel *items;
    std::function<void(int)> preview, open, favorite, menu;
    void setCompact(bool on);
    bool compact() const { return dense; }
    void showId(int id, bool scroll = true);
    void step(int delta);
    void setPreviewId(int id);
    int previewId() const { return previewing; }
    int hoverIndex() const { return hover; }
    double highlight() const { return glow; }
    QRect bookmarkBox(const QRect &rect) const;
    QString emptyText;
    QString emptyTip;

protected:
    void resizeEvent(QResizeEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    void arrange();
    void hoverAt(QPoint pos);
    QVariantAnimation fade;
    bool dense = false, savedPressed = false;
    int hover = -1, previewing = -1, pressedId = -1;
    double glow = 0;
};

class TopicSidebar final : public QListWidget {
public:
    TopicSidebar();
    void rebuild(const Library &, const ReadingState &, QString scope);
    void updateCounts(const Library &, const ReadingState &);
    QString scope() const;
    void selectScope(const QString &key);
    static QString scopeName(const QString &key);
};

class LibraryHeading final : public QWidget {
public:
    LibraryHeading();
    void display(const Query &query, int count);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QString scope, title, subtitle;
    QPixmap stars;
    int topic = -1;
};

class QuickShelf final : public QWidget {
public:
    QuickShelf();
    std::function<void(int)> resume;
    std::function<void(QString)> more;
    void setNotes(const Library &, const ReadingState &);

protected:
    void resizeEvent(QResizeEvent *) override;

private:
    void arrange();
    class Tile;
    QLabel *heading;
    QPushButton *seeMore;
    QVector<Tile *> tiles;
    QVector<int> ids;
    bool history = false;
};
