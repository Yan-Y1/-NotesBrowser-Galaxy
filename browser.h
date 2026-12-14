#pragma once
#include "library.h"
#include "reader.h"
#include "results.h"
#include "topicmap.h"
#include <QFutureWatcher>
#include <memory>

struct Classification;
class WindowBar;

class Browser final : public QWidget {
public:
    explicit Browser(QString initialRoot, bool automation = false);
    ~Browser() override;
    void start();
    std::function<void()> ready;
    void refreshWithAi(std::function<void(QString)> done);
    QString aiState() const;
    void shotAiSettings(const QString &path);
    int noteCount() const { return library.notes.size(); }
    QString rootPath() const { return library.root; }
    int topicCount() const { return library.topicCount(); }
    int reusedCount() const { return library.reused; }
    int timeToIndex() const { return indexTime; }
    double benchSwitch(int rounds);
    bool checkMap();
    bool checkFilters();
    bool checkWorkflow();
    bool checkRefresh();
    bool checkReader();
    void prepareShot(const QString &mode, const QString &term);

protected:
    void resizeEvent(QResizeEvent *) override;
    void changeEvent(QEvent *) override;
    void closeEvent(QCloseEvent *) override;
    bool nativeEvent(const QByteArray &, void *, long *) override;

private:
    const bool unattended;
    QString firstRoot;
    Library library;
    ReadingState state;
    Query query;
    struct Visit {
        QString path;
        double position;
    };
    QVector<Visit> trail;
    bool focusing = false, pendingAi = false, loading = false, hadIndex = false, fromHomeSearch = false;
    int indexTime = 0;
    QString anchorPath;
    int anchorOffset = 0;
    QTimer debounce, tipTimer;
    QElapsedTimer indexWatch;
    QFutureWatcher<Library> watcher;
    std::unique_ptr<Classification> ai;
    std::function<void(QString)> doneAi;
    QSettings settings;

    WindowBar *top;
    QLineEdit *search;
    QLabel *keycap, *tip, *summary;
    QPushButton *mapTab, *listTab, *savedTab, *refreshBtn, *folderBtn, *options, *maximize;
    QStackedWidget *pages;
    QWidget *home, *collection, *resultsPanel;
    TopicMap *map;
    QuickShelf *shelf;
    TopicSidebar *side;
    QSplitter *hs;
    LibraryHeading *heading;
    ResultView *results;
    Reader *reader;
    QComboBox *order;
    QPushButton *grid, *list, *allResults, *backButton;
    QMenu *settingsMenu;
    QAction *aiAction, *motionAction, *rootAction;
    void makeHeader(QVBoxLayout *layout);
    void makeHome();
    void makeLibrary();
    void connectActions();
    void registerKeys();
    void adjustLayout();
    void updateTabs();
    void showSettings();
    void chooseRoot();
    void load(const QString &root, bool classifyAfter);
    void applyLibrary(Library next);
    void finishLoad();
    void classifyPending();
    void updateBusy();
    void openAiSettings();
    void notify(QString message, int duration = 2800);
    void saveSession();
    void savePosition();
    void homePage();
    void navigate(QString scope, bool keepSearch = false, SortOrder sort = SortOrder::Smart);
    void searchEdited();
    void updateResults(bool reset = true);
    void toggleSaved(int id);
    void openNote(int id, bool link = false, const QString &heading = {}, double where = -1);
    void closeNote(bool anchor = true);
    void openNative(int id, bool obsidian);
    void noteMenu(int id);
    void assignTopic(int id, const QString &key);
    void back();
    void updateReaderActions();
    void toggleFocus();
    void setList(bool dense);
    void storeAnchor();
    void restoreAnchor();
    int noteUnderCursor() const;
};
