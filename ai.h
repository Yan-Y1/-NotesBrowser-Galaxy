#pragma once
#include "library.h"
#include <QtWidgets>
#include <QtNetwork>
#include <functional>

// ------------------------------------------------------------------ AI 智能归类
// 配置与分类缓存都放在笔记库的 _笔记工具/ 下，Qt 程序与 Python 重建脚本共用同一份。
static bool aiKeyValid(const QString &k) {
    return topics().at(topicIndex(k)).key == k;
}

// 内置提示词（无需用户填写）：让模型把新笔记放进最贴切的主题分组。
static const char *AI_SYSTEM_PROMPT =
    "你是「嵌入式课程笔记库」的分类助手。笔记库有固定的 11 "
    "个主题分组，你的任务是：为每篇笔记挑选最贴切的一个分组。\n"
    "\n"
    "可选分组（key｜名称｜判别要点）：\n"
    "rtos｜FreeRTOS / RTOS "
    "内核｜任务创建与调度、TCB、PendSV、信号量、队列、互斥量、临界区、优先级反转、时间片、任务通知\n"
    "core｜Cortex-M3 内核 · "
    "异常与中断｜NVIC、向量表、异常/中断优先级分组、SVC/SysTick/HardFault、栈帧、PRIMASK/"
    "BASEPRI、内核寄存器\n"
    "porting｜系统移植 · RK3568 Linux 驱动｜uboot、内核移植、设备树、buildroot、交叉编译、根文件系统、SDK "
    "镜像、烧录、驱动开发、RK3568\n"
    "review｜复习提纲 · "
    "面试速查｜面试题、晨考、背诵、知识点清单、速查表、简答题与答案、阶段总结、错题、提纲\n"
    "stm32｜STM32 "
    "基础与片上外设｜GPIO、RCC/时钟树、复位、低功耗、看门狗、RTC、ADC、定时器/PWM、DMA、编码器、OLED、Keil "
    "建工程\n"
    "proto｜通信协议与联网｜I2C、SPI、USART/串口、RS485/Modbus、CRC、MQTT、HTTP、ESP8266/WiFi、蓝牙、TCP/IP\n"
    "circuit｜电路 · 元器件 · 数电模电｜原理图、PCB、电容电感、三极管/MOS 管、运放、数电模电、电平与电源\n"
    "cpp｜C++ 语言｜类与对象、继承多态、虚函数表、模板、引用、运算符重载、STL、智能指针、构造/拷贝构造\n"
    "qt｜Qt 应用开发｜信号与槽、QWidget、控件、布局、事件、QThread/QTimer、QLabel/QTableWidget、UI 界面\n"
    "linux｜Linux / 系统编程基础｜Shell 命令、进程线程、互斥锁/条件变量、socket 网络编程、sqlite、管道、git\n"
    "misc｜碎片 / 待整理｜确实与以上都无关，或内容过少无法判断\n"
    "\n"
    "判别规则：\n"
    "1. 以笔记的实际内容为主，文件名只作参考；像 1.md、y.md、未命名.md 这类无意义文件名必须依据正文判断。\n"
    "2. 一篇笔记涉及多个主题时，选篇幅最多、最核心的那一个。\n"
    "3. 只要是「面试题 / 晨考 / 背诵 / 知识点清单 / 速查 / 提纲」形式的资料，无论内容讲的是 STM32 还是 "
    "C++，一律归 review。\n"
    "4. 只有实在无法归入任何主题时才用 misc，尽量不要用 misc。\n"
    "5. 只能从上面 11 个 key 里选，不要自造分类。\n"
    "\n"
    "严格只输出 JSON，不要解释、不要 Markdown 代码块。格式：\n"
    "{\"results\":[{\"id\":1,\"cat\":\"stm32\"},{\"id\":2,\"cat\":\"review\"}]}\n"
    "id 必须与输入中的 id 一一对应，一篇都不能漏。\n";

struct AiConfig {
    bool enabled = false;
    QString baseUrl = QString::fromUtf8("https://api.deepseek.com/v1");
    QString apiKey;
    QString model = QString::fromUtf8("deepseek-chat");
    int timeoutSec = 40;
    bool valid() const {
        return enabled && !baseUrl.trimmed().isEmpty() && !apiKey.trimmed().isEmpty() &&
               !model.trimmed().isEmpty();
    }
};

struct AiItem {
    int id = -1;
    QString rel, title, excerpt;
};

static QString aiCfgPath(const QString &root) {
    return root + "/_笔记工具/ai-config.json";
}
static QString aiCachePath(const QString &root) {
    return root + "/_笔记工具/ai-classify.json";
}

static AiConfig loadAiConfig(const QString &path) {
    AiConfig c;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return c;
    QJsonParseError pe;
    QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &pe);
    f.close();
    if (pe.error != QJsonParseError::NoError || !d.isObject())
        return c;
    QJsonObject o = d.object();
    c.enabled = o.value("enabled").toBool(false);
    c.baseUrl = o.value("baseUrl").toString(c.baseUrl);
    c.apiKey = o.value("apiKey").toString();
    c.model = o.value("model").toString(c.model);
    c.timeoutSec = o.value("timeoutSec").toInt(40);
    return c;
}
static bool writeJson(const QString &path, const QJsonObject &object) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Indented);
    return file.write(data) == data.size() && file.commit();
}
static bool saveAiConfig(const QString &path, const AiConfig &c) {
    QJsonObject o;
    o["enabled"] = c.enabled;
    o["baseUrl"] = c.baseUrl;
    o["apiKey"] = c.apiKey;
    o["model"] = c.model;
    o["timeoutSec"] = c.timeoutSec;
    return writeJson(path, o);
}
static QHash<QString, AiEntry> loadAiCache(const QString &path) {
    QHash<QString, AiEntry> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    QJsonParseError pe;
    QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &pe);
    f.close();
    if (pe.error != QJsonParseError::NoError || !d.isObject())
        return out;
    QJsonObject items = d.object().value("items").toObject();
    for (auto it = items.begin(); it != items.end(); ++it) {
        QJsonObject v = it.value().toObject();
        QString cat = v.value("cat").toString();
        if (!aiKeyValid(cat))
            continue;
        AiEntry e;
        e.cat = cat;
        e.mtime = qint64(v.value("mtime").toDouble(0));
        out.insert(it.key(), e);
    }
    return out;
}
static bool saveAiCache(const QString &path, const QHash<QString, AiEntry> &cache) {
    QJsonObject items;
    for (auto it = cache.begin(); it != cache.end(); ++it) {
        QJsonObject v;
        v["cat"] = it.value().cat;
        v["mtime"] = double(it.value().mtime);
        v["by"] = "ai";
        items.insert(it.key(), v);
    }
    QJsonObject o;
    o["version"] = 1;
    o["items"] = items;
    return writeJson(path, o);
}

// OpenAI 兼容 /chat/completions 客户端（QtNetwork，异步，不阻塞界面）
class AiClassifier : public QObject {
public:
    explicit AiClassifier(QObject *p = nullptr) : QObject(p), nam(new QNetworkAccessManager(this)) {}

    using Done = std::function<void(QHash<int, QString> cats, QString err)>;
    void run(const AiConfig &cfg, const QVector<AiItem> &items, Done done) {
        m_cfg = cfg;
        m_done = std::move(done);
        m_result.clear();
        m_batches.clear();
        m_idx = 0;
        for (int i = 0; i < items.size(); i += 20) {
            QVector<AiItem> b;
            for (int j = i; j < qMin(i + 20, items.size()); ++j)
                b << items[j];
            m_batches << b;
        }
        nextBatch();
    }
    void test(const AiConfig &cfg, std::function<void(bool, QString)> done) {
        m_cfg = cfg;
        QVector<AiItem> one;
        AiItem it;
        it.id = 1;
        it.rel = "test.md";
        it.title = QString::fromUtf8("连接测试");
        it.excerpt = QString::fromUtf8("FreeRTOS 任务创建与调度示例");
        one << it;
        postBatch(one, [done](QHash<int, QString> r, QString err) {
            if (!err.isEmpty())
                done(false, err);
            else
                done(true, QString::fromUtf8("连接正常 · 模型已按提示词返回分类 %1").arg(r.value(1, "?")));
        });
    }

private:
    void nextBatch() {
        if (m_idx >= m_batches.size()) {
            Done d = m_done;
            m_done = Done();
            if (d)
                d(m_result, QString());
            return;
        }
        const QVector<AiItem> batch = m_batches.at(m_idx);
        postBatch(batch, [this](QHash<int, QString> r, QString err) {
            if (!err.isEmpty()) {
                Done d = m_done;
                m_done = Done();
                if (d)
                    d(QHash<int, QString>(), err);
                return;
            }
            for (auto it = r.begin(); it != r.end(); ++it)
                m_result.insert(it.key(), it.value());
            ++m_idx;
            nextBatch();
        });
    }
    static void parseContent(QString s, QHash<int, QString> &out, QString &err) {
        s = s.trimmed();
        if (s.startsWith("```")) {
            int p = s.indexOf('\n');
            if (p >= 0)
                s = s.mid(p + 1);
            int q = s.lastIndexOf("```");
            if (q >= 0)
                s = s.left(q);
            s = s.trimmed();
        }
        int a = s.indexOf('{'), b = s.lastIndexOf('}');
        if (a >= 0 && b > a)
            s = s.mid(a, b - a + 1);
        QJsonParseError pe;
        QJsonDocument d = QJsonDocument::fromJson(s.toUtf8(), &pe);
        if (pe.error != QJsonParseError::NoError) {
            err = QString::fromUtf8("模型返回的 JSON 无法解析：") + pe.errorString();
            return;
        }
        QJsonArray rs = d.object().value("results").toArray();
        for (const QJsonValue &v : rs) {
            QJsonObject o = v.toObject();
            int id = o.value("id").toInt(-1);
            QString cat = o.value("cat").toString();
            if (id < 0 || !aiKeyValid(cat) || out.contains(id)) {
                err = QStringLiteral("返回了无效或重复的分类，已保留本地分类");
                return;
            }
            out.insert(id, cat);
        }
        if (out.isEmpty())
            err = QString::fromUtf8("模型未返回任何有效分类（检查模型名是否正确、是否遵循 JSON 输出）");
    }
    void postBatch(const QVector<AiItem> &batch, std::function<void(QHash<int, QString>, QString)> cb) {
        QJsonArray arr;
        for (const AiItem &it : batch) {
            QJsonObject o;
            o["id"] = it.id;
            o["file"] = it.rel;
            o["title"] = it.title;
            o["excerpt"] = it.excerpt;
            arr.append(o);
        }
        QJsonObject sys, user, body;
        QJsonArray msgs;
        sys["role"] = "system";
        sys["content"] = QString::fromUtf8(AI_SYSTEM_PROMPT);
        user["role"] = "user";
        user["content"] = QString::fromUtf8("待分类笔记（JSON 数组）：\n") +
                          QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
        msgs.append(sys);
        msgs.append(user);
        body["model"] = m_cfg.model;
        body["messages"] = msgs;
        body["temperature"] = 0;
        body["stream"] = false;
        QByteArray data = QJsonDocument(body).toJson(QJsonDocument::Compact);

        QString url = m_cfg.baseUrl.trimmed();
        while (url.endsWith('/'))
            url.chop(1);
        if (!url.endsWith("/chat/completions"))
            url += "/chat/completions";
        QNetworkRequest req;
        req.setUrl(QUrl(url));
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setRawHeader("Authorization", "Bearer " + m_cfg.apiKey.trimmed().toUtf8());
        req.setRawHeader("Accept", "application/json");
        QNetworkReply *rep = nam->post(req, data);
        rep->setProperty("nbTimeout", false);

        auto *timer = new QTimer(rep);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [rep]() {
            rep->setProperty("nbTimeout", true);
            if (!rep->isFinished())
                rep->abort();
        });
        timer->start(qBound(5, m_cfg.timeoutSec, 180) * 1000);

        connect(rep, &QNetworkReply::finished, this, [rep, timer, cb, batch]() {
            timer->stop();
            timer->deleteLater();
            const bool timedOut = rep->property("nbTimeout").toBool();
            const QNetworkReply::NetworkError code = rep->error();
            const QString errText = rep->errorString();
            const int http = rep->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            QByteArray body = rep->readAll();
            rep->deleteLater();
            if (timedOut) {
                cb({}, QString::fromUtf8("请求超时（可在设置里调大超时秒数）"));
                return;
            }
            if (code != QNetworkReply::NoError) {
                QString e = errText;
                if (e.contains("TLS", Qt::CaseInsensitive) || e.contains("SSL", Qt::CaseInsensitive))
                    e += QString::fromUtf8("（https 需要运行目录内有 libssl-1_1.dll / libcrypto-1_1.dll）");
                cb({}, QString("HTTP %1：%2").arg(http).arg(e));
                return;
            }
            QJsonParseError pe;
            QJsonDocument d = QJsonDocument::fromJson(body, &pe);
            if (pe.error != QJsonParseError::NoError) {
                cb({}, QString::fromUtf8("响应不是合法 JSON：") + pe.errorString());
                return;
            }
            QJsonObject root = d.object();
            if (root.contains("error")) {
                cb({}, QString::fromUtf8("API 返回错误：") +
                           root.value("error").toObject().value("message").toString());
                return;
            }
            QString content = root.value("choices")
                                  .toArray()
                                  .at(0)
                                  .toObject()
                                  .value("message")
                                  .toObject()
                                  .value("content")
                                  .toString();
            QHash<int, QString> result;
            QString err;
            parseContent(content, result, err);
            if (err.isEmpty() && result.size() != batch.size())
                err = QStringLiteral("返回的分类数量与请求不一致，已保留本地分类");
            if (err.isEmpty()) {
                for (const auto &it : batch) {
                    if (!result.contains(it.id)) {
                        err = QStringLiteral("返回结果缺少笔记，已保留本地分类");
                        break;
                    }
                }
            }
            cb(result, err);
        });
    }
    QNetworkAccessManager *nam;
    AiConfig m_cfg;
    Done m_done;
    QHash<int, QString> m_result;
    QVector<QVector<AiItem>> m_batches;
    int m_idx = 0;
};

// 无边框设置窗口：与主窗口同一套视觉语言
class AiSettingsDialog : public QDialog {
public:
    AiSettingsDialog(const AiConfig &cfg, AiClassifier *ai, QWidget *parent = nullptr)
        : QDialog(parent), m_ai(ai) {
        setWindowTitle(QString::fromUtf8("AI 设置"));
        setWindowIcon(qApp->windowIcon());
        setWindowFlags(Qt::FramelessWindowHint | Qt::Dialog);
        setMinimumWidth(560);
        setStyleSheet(
            "QDialog{background:#070a18;border:1px solid #232c4c;border-radius:6px;"
            "color:#e9ecef;font-family:'Microsoft YaHei','Segoe UI';font-size:13px}"
            "QLabel{background:transparent}"
            "QLineEdit,QComboBox,QSpinBox,QPlainTextEdit{background:#131a34;border:1px solid #232c4c;"
            "border-radius:8px;padding:7px 10px;color:#e9ecef;selection-background-color:#6356c8}"
            "QLineEdit:focus,QComboBox:focus{border:1px solid #9fafff}"
            "QComboBox::drop-down{border:0;width:22px}"
            "QComboBox QAbstractItemView{background:#131a34;color:#e9ecef;selection-background-color:#6356c8}"
            "QCheckBox{color:#cdd3da;spacing:8px}"
            "QCheckBox::indicator{width:16px;height:16px;border:1px solid "
            "#3a4049;border-radius:3px;background:#131a34}"
            "QCheckBox::indicator:checked{background:#9fafff;border:1px solid #9fafff}"
            "QPushButton{background:#131a34;border:1px solid #232c4c;border-radius:8px;"
            "padding:7px 13px;color:#cdd3da}"
            "QPushButton:hover{border:1px solid #3a4049;background:#131a34;color:#e9ecef}"
            "QPushButton:disabled{color:#899bb2}");

        auto *v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 0, 14);
        v->setSpacing(0);

        // 自定义标题栏
        auto *bar = new QWidget(this);
        bar->setFixedHeight(44);
        bar->setStyleSheet("background:#0e1329;border-bottom:1px solid #232c4c;"
                           "border-top-left-radius:6px;border-top-right-radius:6px");
        auto *bh = new QHBoxLayout(bar);
        bh->setContentsMargins(16, 0, 8, 0);
        bh->setSpacing(10);
        auto *mark = new QLabel(bar);
        mark->setFixedSize(24, 24);
        mark->setAlignment(Qt::AlignCenter);
        mark->setPixmap(qApp->windowIcon().pixmap(24, 24));
        mark->setStyleSheet("background:transparent;border:none");
        mark->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        auto *ttl = new QLabel(QString::fromUtf8("AI 设置"), bar);
        ttl->setStyleSheet("font-size:14px;font-weight:600;color:#e9ecef");
        ttl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        bh->addWidget(mark);
        bh->addWidget(ttl);
        bh->addStretch(1);
        auto *x = new QPushButton("✕", bar);
        x->setFixedSize(38, 30);
        x->setFlat(true);
        x->setStyleSheet("QPushButton{background:transparent;border:0;color:#aebdce}"
                         "QPushButton:hover{background:#a83c3c;color:#ffffff;border-radius:7px}");
        connect(x, &QPushButton::clicked, this, &QDialog::reject);
        bh->addWidget(x);
        v->addWidget(bar);

        auto *content = new QVBoxLayout();
        content->setContentsMargins(22, 16, 22, 0);
        content->setSpacing(10);
        v->addLayout(content);

        auto *intro = new QLabel(
            QString::fromUtf8(
                "启用后，点击「刷新」会向所选服务商发送新增或修改过的笔记路径、标题和前 320 个字符。"
                "启动和本地搜索不会联网。密钥以明文保存在笔记目录中的 "
                "<b>_笔记工具/ai-config.json</b>，请留意同步范围。"),
            this);
        intro->setWordWrap(true);
        intro->setStyleSheet("color:#aebdce;font-size:12px;line-height:150%");
        content->addWidget(intro);

        m_enable = new QCheckBox(QString::fromUtf8("启用 AI 智能归类（刷新时自动归类最新笔记）"), this);
        m_enable->setChecked(cfg.enabled);
        content->addWidget(m_enable);

        auto *form = new QFormLayout();
        form->setLabelAlignment(Qt::AlignRight);
        form->setSpacing(10);
        m_preset = new QComboBox(this);
        m_preset->addItem(QString::fromUtf8("— 选择服务商，自动填入下方 —"));
        m_preset->addItem("DeepSeek");
        m_preset->addItem(QString::fromUtf8("腾讯混元"));
        m_preset->addItem(QString::fromUtf8("硅基流动 SiliconFlow"));
        m_preset->addItem(QString::fromUtf8("月之暗面 Kimi"));
        m_preset->addItem("OpenAI");
        m_preset->addItem(QString::fromUtf8("本地 Ollama"));
        form->addRow(QString::fromUtf8("快速预设"), m_preset);
        m_url = new QLineEdit(cfg.baseUrl, this);
        m_url->setPlaceholderText("https://api.deepseek.com/v1");
        form->addRow("API Base URL", m_url);
        m_key = new QLineEdit(cfg.apiKey, this);
        m_key->setEchoMode(QLineEdit::Password);
        m_key->setPlaceholderText(QString::fromUtf8("填写自己的 API Key"));
        form->addRow("API Key", m_key);
        m_model = new QLineEdit(cfg.model, this);
        m_model->setPlaceholderText(QString::fromUtf8("按你账号实际可用的模型名填写"));
        form->addRow(QString::fromUtf8("模型名"), m_model);
        m_timeout = new QSpinBox(this);
        m_timeout->setRange(5, 180);
        m_timeout->setValue(qBound(5, cfg.timeoutSec, 180));
        m_timeout->setSuffix(QString::fromUtf8(" 秒"));
        form->addRow(QString::fromUtf8("超时"), m_timeout);
        content->addLayout(form);

        connect(m_preset, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
                [this](int i) {
                    static const char *urls[] = {"",
                                                 "https://api.deepseek.com/v1",
                                                 "https://api.hunyuan.cloud.tencent.com/v1",
                                                 "https://api.siliconflow.cn/v1",
                                                 "https://api.moonshot.cn/v1",
                                                 "https://api.openai.com/v1",
                                                 "http://127.0.0.1:11434/v1"};
                    static const char *models[] = {"",
                                                   "deepseek-chat",
                                                   "hunyuan-turbo",
                                                   "Qwen/Qwen2.5-7B-Instruct",
                                                   "moonshot-v1-8k",
                                                   "gpt-4o-mini",
                                                   "qwen2.5"};
                    if (i <= 0 || i >= int(sizeof(urls) / sizeof(urls[0])))
                        return;
                    if (QUrl(m_url->text()).host() != QUrl(QLatin1String(urls[i])).host())
                        m_key->clear();
                    m_url->setText(QLatin1String(urls[i]));
                    m_model->setText(QLatin1String(models[i]));
                });
        m_preset->setCurrentIndex(0);

        auto *tools = new QHBoxLayout();
        tools->setSpacing(9);
        m_test = new QPushButton(QString::fromUtf8("测试连接"), this);
        m_viewPrompt = new QPushButton(QString::fromUtf8("查看内置提示词"), this);
        m_clear = new QPushButton(QString::fromUtf8("清空分类缓存"), this);
        tools->addWidget(m_test);
        tools->addWidget(m_viewPrompt);
        tools->addWidget(m_clear);
        tools->addStretch(1);
        content->addLayout(tools);

        m_status = new QLabel(QString::fromUtf8("未测试"), this);
        m_status->setWordWrap(true);
        m_status->setTextFormat(Qt::PlainText);
        m_status->setStyleSheet("color:#aebdce;font-size:12px");
        content->addWidget(m_status);

        m_promptView = new QPlainTextEdit(QString::fromUtf8(AI_SYSTEM_PROMPT), this);
        m_promptView->setReadOnly(true);
        m_promptView->setMaximumHeight(
            qBound(70, QGuiApplication::primaryScreen()->availableGeometry().height() - 610, 190));
        m_promptView->hide();
        content->addWidget(m_promptView);

        m_buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
        m_buttons->button(QDialogButtonBox::Save)->setText(QString::fromUtf8("保存"));
        m_buttons->button(QDialogButtonBox::Cancel)->setText(QString::fromUtf8("取消"));
        content->addSpacing(4);
        content->addWidget(m_buttons);
        connect(m_buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

        connect(m_test, &QPushButton::clicked, this, [this]() {
            AiConfig c = config();
            if (c.baseUrl.trimmed().isEmpty() || c.apiKey.trimmed().isEmpty() ||
                c.model.trimmed().isEmpty()) {
                m_status->setText(QString::fromUtf8("请先填好 Base URL、API Key 和模型名"));
                return;
            }
            m_test->setEnabled(false);
            m_status->setText(QString::fromUtf8("正在连接…"));
            QPointer<AiSettingsDialog> guard(this);
            m_ai->test(c, [guard, this](bool ok, QString msg) {
                if (!guard)
                    return; // 窗口已关闭，不再触碰控件
                m_test->setEnabled(true);
                m_status->setText(ok ? QString::fromUtf8("成功 · ") + msg
                                     : QString::fromUtf8("失败 · ") + msg);
            });
        });
        connect(m_viewPrompt, &QPushButton::clicked, this, [this]() {
            const bool show = m_promptView->isHidden();
            m_promptView->setVisible(show);
            m_viewPrompt->setText(show ? QString::fromUtf8("收起提示词")
                                       : QString::fromUtf8("查看内置提示词"));
            adjustSize();
        });
        connect(m_clear, &QPushButton::clicked, this, [this]() {
            m_clearCache = true;
            m_clear->setEnabled(false);
            m_status->setText(
                QString::fromUtf8("已标记清空：保存后所有笔记回到关键词分类，下次刷新会重新用 AI 归类"));
        });
    }
    AiConfig config() const {
        AiConfig c;
        c.enabled = m_enable->isChecked();
        c.baseUrl = m_url->text().trimmed();
        c.apiKey = m_key->text().trimmed();
        c.model = m_model->text().trimmed();
        c.timeoutSec = m_timeout->value();
        return c;
    }
    bool clearCacheRequested() const { return m_clearCache; }

protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && e->pos().y() < 44)
            m_drag = e->globalPos() - frameGeometry().topLeft();
        QDialog::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if ((e->buttons() & Qt::LeftButton) && e->pos().y() < 60)
            move(e->globalPos() - m_drag);
        QDialog::mouseMoveEvent(e);
    }

private:
    AiClassifier *m_ai;
    QCheckBox *m_enable;
    QComboBox *m_preset;
    QLineEdit *m_url, *m_key, *m_model;
    QSpinBox *m_timeout;
    QPushButton *m_test, *m_viewPrompt, *m_clear;
    QLabel *m_status;
    QPlainTextEdit *m_promptView;
    QDialogButtonBox *m_buttons;
    QPoint m_drag;
    bool m_clearCache = false;
};
