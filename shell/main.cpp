#include <QtWidgets>
#include <windows.h>
#include <shellapi.h>

class Panel final : public QWidget {
    static constexpr UINT notify = WM_APP + 22;
    UINT restart = RegisterWindowMessageW(L"TaskbarCreated");
    QSettings prefs{"NYX", "Blackwall"};
    APPBARDATA bar{};
    bool registered = false, busy = false, pending = false;
    QPushButton *tasks, *clock, *memory;
    QCalendarWidget calendar;
    QTimer tick;

    void reserve() {
        if (busy) return;
        QScopedValueRollback<bool> lock(busy, true);
        if (!registered) {
            registered = SHAppBarMessage(ABM_NEW, &bar) != 0;
            if (!registered) {
                QMessageBox::warning(this, "NYX", "Explorer refused AppBar registration.");
                QTimer::singleShot(0, qApp, &QCoreApplication::quit);
                return;
            }
        }
        MONITORINFO m{sizeof(MONITORINFO)};
        if (!GetMonitorInfoW(MonitorFromPoint(POINT{0,0}, MONITOR_DEFAULTTOPRIMARY), &m)) return;
        const int h = MulDiv(prefs.value("height",40).toInt(), GetDpiForWindow(bar.hWnd), 96);
        bar.uEdge = ABE_TOP;
        bar.rc = m.rcMonitor;
        bar.rc.bottom = bar.rc.top + h;
        SHAppBarMessage(ABM_QUERYPOS, &bar);
        bar.rc.bottom = bar.rc.top + h;
        SHAppBarMessage(ABM_SETPOS, &bar);
        const RECT r = bar.rc;
        SetWindowPos(bar.hWnd, HWND_TOPMOST, r.left, r.top, r.right-r.left,
                     r.bottom-r.top, SWP_NOACTIVATE);
    }

    bool nativeEvent(const QByteArray &type, void *data, qintptr *result) override {
        auto msg = static_cast<MSG*>(data);
        if (bar.hWnd && (msg->message == restart || msg->message == WM_DISPLAYCHANGE ||
            msg->message == WM_DPICHANGED || (msg->message == notify && msg->wParam == ABN_POSCHANGED))) {
            if (msg->message == restart) registered = false;
            if (!busy && !pending) {
                pending = true;
                QTimer::singleShot(80,this,[this]{ pending=false; reserve(); });
            }
        }
        if (registered && msg->message==notify && msg->wParam==ABN_FULLSCREENAPP)
            SetWindowPos(bar.hWnd,msg->lParam ? HWND_BOTTOM : HWND_TOPMOST,0,0,0,0,
                         SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
        return QWidget::nativeEvent(type,data,result);
    }

    static void launch(const wchar_t *cmd) {
        ShellExecuteW(nullptr,L"open",cmd,nullptr,nullptr,SW_SHOWNORMAL);
    }

    static BOOL CALLBACK collect(HWND hwnd, LPARAM p) {
        if (!IsWindowVisible(hwnd) || GetWindow(hwnd,GW_OWNER) ||
            (GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)) return TRUE;
        wchar_t title[256]{};
        if (GetWindowTextW(hwnd,title,256) && hwnd != GetShellWindow()) {
            auto a = reinterpret_cast<QMenu*>(p)->addAction(QString::fromWCharArray(title).replace("&","&&"));
            QObject::connect(a,&QAction::triggered,[hwnd]{
                if (!IsWindow(hwnd)) return;
                if (IsIconic(hwnd)) ShowWindowAsync(hwnd,SW_RESTORE);
                SetForegroundWindow(hwnd);
            });
        }
        return TRUE;
    }

    void settings(QPoint pos) {
        QMenu menu;
        menu.addSection("BLACKWALL   /   Панель");
        auto heights = menu.addMenu("Высота");
        for (int h : {34,40,48,56}) {
            auto a = heights->addAction(QString::number(h)+" px");
            a->setCheckable(true);
            a->setChecked(prefs.value("height",40).toInt()==h);
            connect(a,&QAction::triggered,this,[this,h]{ prefs.setValue("height",h); reserve(); });
        }
        auto toggle = [&](QString label, QString key, QWidget *widget) {
            auto a=menu.addAction(label);
            a->setCheckable(true);
            a->setChecked(!widget->isHidden());
            connect(a,&QAction::toggled,this,[this,key,widget](bool on){
                prefs.setValue(key,on);
                widget->setVisible(on);
            });
        };
        toggle("Окна","tasks",tasks);
        toggle("Память","memory",memory);
        toggle("Часы","clock",clock);
        menu.addSeparator();
        menu.addAction("Закрыть NYX",qApp,&QCoreApplication::quit);
        menu.exec(pos);
    }

    void updateStats() {
        MEMORYSTATUSEX stats{sizeof(MEMORYSTATUSEX)};
        if (GlobalMemoryStatusEx(&stats))
            memory->setText(QString("RAM   %1%").arg(stats.dwMemoryLoad));
        clock->setText(QDateTime::currentDateTime().toString("dd.MM   HH:mm:ss"));
    }

public:
    Panel() : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint) {
        setObjectName("panel");
        setAttribute(Qt::WA_ShowWithoutActivating);
        auto row = new QHBoxLayout(this);
        row->setContentsMargins(8,3,8,3);
        row->setSpacing(4);
        auto button=[&](QString label,QString key){
            auto b=new QPushButton(label,this);
            row->addWidget(b);
            b->setVisible(prefs.value(key,true).toBool());
            return b;
        };
        auto start=button("◆   NYX","start");
        start->setObjectName("brand");
        connect(start,&QPushButton::clicked,this,[this,start]{
            QMenu m;
            m.addAction("Приложения",[]{launch(L"shell:AppsFolder");});
            m.addAction("Проводник",[]{launch(L"explorer.exe");});
            m.addAction("Терминал",[]{launch(L"wt.exe");});
            m.addAction("Параметры Windows",[]{launch(L"ms-settings:");});
            m.addSeparator();
            m.addAction("Закрыть NYX",qApp,&QCoreApplication::quit);
            m.exec(start->mapToGlobal(QPoint(0,start->height())));
        });
        tasks=button("▤   Окна","tasks");
        connect(tasks,&QPushButton::clicked,this,[this]{
            QMenu menu;
            EnumWindows(collect,reinterpret_cast<LPARAM>(&menu));
            menu.exec(tasks->mapToGlobal(QPoint(0,tasks->height())));
        });
        row->addStretch();
        memory=button("RAM","memory");
        connect(memory,&QPushButton::clicked,[]{launch(L"taskmgr.exe");});
        auto sound=button("Звук","sound");
        connect(sound,&QPushButton::clicked,[]{launch(L"ms-settings:sound");});
        clock=button("","clock");
        calendar.setWindowFlags(Qt::Popup);
        connect(clock,&QPushButton::clicked,this,[this]{
            calendar.setSelectedDate(QDate::currentDate());
            calendar.adjustSize();
            calendar.move(mapToGlobal(QPoint(width()-calendar.width()-8,height()+4)));
            calendar.show();
        });
        auto edit=button("⋮","edit");
        connect(edit,&QPushButton::clicked,this,[this]{settings(QCursor::pos());});
        setContextMenuPolicy(Qt::CustomContextMenu);
        connect(this,&QWidget::customContextMenuRequested,this,[this](QPoint p){settings(mapToGlobal(p));});
        connect(&tick,&QTimer::timeout,this,[this]{updateStats();});
        updateStats();
        tick.start(1000);
    }

    void start(bool smoke) {
        resize(1100,40);
        show();
        if (smoke) {
            QTimer::singleShot(250,this,[this]{
                qApp->exit(isVisible() && !grab().isNull() && !clock->text().isEmpty() ? 0 : 1);
            });
            return;
        }
        bar.cbSize=sizeof(bar);
        bar.hWnd=reinterpret_cast<HWND>(winId());
        bar.uCallbackMessage=notify;
        reserve();
    }

    ~Panel() override {
        if (registered) SHAppBarMessage(ABM_REMOVE,&bar);
    }
};

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setStyle("Fusion");
    app.setStyleSheet(R"(
        QWidget {font: 10pt "Segoe UI"; color:#eeeaf6; background:#212128;}
        QWidget#panel {background:#19191f;}
        QPushButton {border:none; border-radius:5px; background:transparent; padding:4px 10px;}
        QPushButton#brand {color:#c6a5ff; font-weight:bold;}
        QPushButton:hover,QMenu::item:selected {background:#493967;}
        QMenu {padding:6px; border:1px solid #49424f;}
        QMenu::item {padding:7px 22px;}
        QCalendarWidget QAbstractItemView {selection-background-color:#7045aa;}
    )");
    bool smoke=app.arguments().contains("--smoke");
    QLockFile lock(QDir::temp().filePath("nyx-blackwall-panel.lock"));
    if (!smoke && !lock.tryLock(0)) return 2;
    Panel panel;
    panel.start(smoke);
    return app.exec();
}
