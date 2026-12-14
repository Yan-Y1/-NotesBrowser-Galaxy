#pragma once
#include "art.h"
#include "library.h"
#include <functional>

class Reader final : public QFrame {
public:
    explicit Reader(const Library &, const ReadingState &);
    std::function<void()> dismiss, back, toggleFocus;
    std::function<void(int)> openFile, openObsidian, favorite, step;
    std::function<void(int, QString)> follow;
    std::function<void(QString)> status;
    void display(int id, double progress, const QStringList &terms, const QString &heading = {});
    void reset();
    bool retainIfUnchanged(const Library &next, int id);
    void setBookmarked(bool on);
    void setNavigation(bool previous, bool next, bool linked, bool focused);
    void beginFind();
    bool closeFind();
    double progress() const;
    int current() const { return noteId; }
    int pointSize() const { return textSize; }
    void setPointSize(int size);
    QTextBrowser *documentView() const { return view; }
    void openLink(const QUrl &url);

protected:
    void resizeEvent(QResizeEvent *) override;

private:
    const Library &lib;
    const ReadingState &reading;
    int noteId = -1, textSize = 15, findOffset = -1;
    quint64 generation = 0;
    QStringList query;
    QLabel *name, *location, *counter;
    QPushButton *dismissBtn, *backBtn, *prevBtn, *nextBtn, *starBtn, *focusBtn, *outlineBtn;
    QMenu *outline;
    QWidget *findBox;
    QLineEdit *find;
    QTextBrowser *view;
    QProgressBar *meter;
    QTimer refit;
    struct Picture {
        QString path;
        int width;
        qint64 modified;
    };
    QVector<Picture> pictures;
    QVector<QTextCursor> imageCursors, matches;
    QString markdown(const Note &note);
    void styleDocument();
    void scaleImages();
    void highlight(const QStringList &terms, bool jump);
    void moveMatch(int step);
    void jumpTo(int position);
    void restoreProgress(double fraction, QString heading);
};
