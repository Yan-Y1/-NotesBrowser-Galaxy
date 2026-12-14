#include "browser.h"
#include <QApplication>
#include <QTimer>

namespace {
QString option(const QStringList &args, QString name) {
    const int pos = args.indexOf(name);
    return pos < 0 ? QString() : args.value(pos + 1);
}
void report(QString name, const QString &message) {
    QFile file(QCoreApplication::applicationDirPath() + "/" + name + ".txt");
    if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        file.write((message + "\n").toUtf8());
}
void theme(QApplication &app) {
    app.setApplicationName("NotesBrowser");
    app.setWindowIcon(Art::logo());
    app.setStyle("Fusion");
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#0e1327"));
    palette.setColor(QPalette::WindowText, QColor("#e6edff"));
    palette.setColor(QPalette::Base, QColor("#0c1427"));
    palette.setColor(QPalette::Text, QColor("#edf0ff"));
    palette.setColor(QPalette::Button, QColor("#1b2843"));
    palette.setColor(QPalette::ButtonText, QColor("#e7eeff"));
    palette.setColor(QPalette::Highlight, QColor("#5048aa"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, QColor("#95beff"));
    palette.setColor(QPalette::PlaceholderText, QColor("#94a4c3"));
    app.setPalette(palette);
    QFile style(":/theme.qss");
    if (style.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
}
} // namespace

int main(int argc, char **argv) {
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    theme(app);
    const auto args = app.arguments();
    const QStringList shots = {"shot", "map",  "topic",  "list",  "hover", "preview",
                               "ai",   "rows", "search", "empty", "read"};
    QString shot;
    for (const auto &key : shots)
        if (args.contains(key == "shot" ? "--shot" : "--shot-" + key))
            shot = key;
    const bool allChecks = args.contains("--check-all");
    const bool checking = allChecks || args.contains("--check-reader") || args.contains("--check-map") ||
                          args.contains("--check-filters") || args.contains("--check-workflow");
    const bool automated = checking || !shot.isEmpty() || args.contains("--bench") ||
                           args.contains("--selftest") || args.contains("--ai-selftest") ||
                           args.contains("--ai-refresh");
    QString root = option(args, "--root");
    if (root.isEmpty())
        root = detectRoot(QCoreApplication::applicationDirPath());
    else
        root = QDir(root).absolutePath();

    // Render diagnostics without shifting focus or modifying the user's reading history.
    std::unique_ptr<QTemporaryDir> sandbox;
    if (automated && !args.contains("--ai-refresh")) {
        sandbox.reset(new QTemporaryDir);
        if (!sandbox->isValid())
            return 2;
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, sandbox->path());
    }
    Browser browser(root, automated);
    if (automated) {
        browser.setAttribute(Qt::WA_DontShowOnScreen);
        const auto dimensions = option(args, "--size").split('x');
        if (dimensions.size() == 2)
            browser.resize(dimensions.first().toInt(), dimensions.last().toInt());
        else if (!args.contains("--auto-size"))
            browser.resize(1440, 920);
    }
    browser.ready = [&] {
        if (!automated)
            return;
        QTimer::singleShot(0, &browser, [&] {
            if (args.contains("--ai-refresh")) {
                browser.refreshWithAi([&](QString result) {
                    report("ai-refresh", result);
                    app.exit(result.startsWith("AI_FAIL") || result.startsWith("ERROR") ? 1 : 0);
                });
                return;
            }
            if (args.contains("--ai-selftest"))
                report("ai-selftest", "OK " + browser.aiState());
            if (args.contains("--selftest") || allChecks)
                report("selftest", QString("OK notes=%1 topics=%2 root=%3 index_ms=%4")
                                       .arg(browser.noteCount())
                                       .arg(browser.topicCount())
                                       .arg(browser.rootPath())
                                       .arg(browser.timeToIndex()));
            if (checking) {
                QStringList failed;
                if ((allChecks || args.contains("--check-map")) && !browser.checkMap())
                    failed << "map";
                if ((allChecks || args.contains("--check-filters")) && !browser.checkFilters())
                    failed << "filters";
                if ((allChecks || args.contains("--check-workflow")) && !browser.checkWorkflow())
                    failed << "workflow";
                if (allChecks && !browser.checkRefresh())
                    failed << "refresh";
                if (args.contains("--check-reader") && !browser.checkReader())
                    failed << "reader";
                report("checks", failed.isEmpty() ? QString("OK reused=%1 rescan_ms=%2")
                                                        .arg(browser.reusedCount())
                                                        .arg(browser.timeToIndex())
                                                  : "Failed " + failed.join(", "));
                if (!failed.isEmpty()) {
                    app.exit(1);
                    return;
                }
            }
            if (args.contains("--bench"))
                report("bench", QString("switch_avg_ms=%1 rounds=60 notes=%2")
                                    .arg(browser.benchSwitch(60), 0, 'f', 3)
                                    .arg(browser.noteCount()));
            if (shot.isEmpty()) {
                app.quit();
                return;
            }
            const QString file = QCoreApplication::applicationDirPath() + "/qt-" +
                                 (shot == "preview" ? "shot-preview"
                                  : shot == "hover" ? "shot-hover"
                                  : shot == "ai"    ? "shot-ai"
                                                    : shot) +
                                 ".png";
            if (shot == "ai") {
                browser.shotAiSettings(file);
                QTimer::singleShot(600, &app, &QCoreApplication::quit);
                return;
            }
            browser.prepareShot(shot, option(args, "--term"));
            QTimer::singleShot(300, &browser, [&, file] { app.exit(browser.grab().save(file) ? 0 : 2); });
        });
    };
    if (automated)
        report("metrics", QString("dpi=%1 scale=%2 available=%3x%4 frame=%5x%6")
                              .arg(QGuiApplication::primaryScreen()->logicalDotsPerInch())
                              .arg(browser.devicePixelRatioF())
                              .arg(QGuiApplication::primaryScreen()->availableSize().width())
                              .arg(QGuiApplication::primaryScreen()->availableSize().height())
                              .arg(browser.width())
                              .arg(browser.height()));
    browser.show();
    browser.start();
    return app.exec();
}
