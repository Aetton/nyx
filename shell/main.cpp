#include "blackwall.h"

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

    QMap<QString,QPushButton*> widgets;
    const QStringList defaults{"start","tasks","space","memory","sound","clock"};
    QStringList order;

    void arrange(QStringList keys) {
        auto check=keys, expected=defaults;
        check.sort();
        expected.sort();
        order=(check==expected ? keys : defaults);
        auto row=static_cast<QHBoxLayout*>(layout());
        while (auto item=row->takeAt(0)) delete item;
        for (const auto &key:order) {
            if (key=="space") row->addStretch();
            else row->addWidget(widgets.value(key));
        }
        row->addWidget(widgets.value("edit"));
    }

    void editor() {
        QDialog dlg(this);
        dlg.setWindowTitle("Blackwall — Редактор панели");
        dlg.resize(390,430);
        auto box=new QVBoxLayout(&dlg);
        box->setContentsMargins(15,13,15,14);
        box->setSpacing(10);
        box->addWidget(Blackwall::heading("Виджеты панели"));
        auto hint=new QLabel("Перетащи виджет выше или ниже разделителя, чтобы сменить край панели. Галочка управляет видимостью.");
        hint->setObjectName("hint");
        hint->setWordWrap(true);
        box->addWidget(hint);
        auto list=new QListWidget;
        list->setDragDropMode(QAbstractItemView::InternalMove);
        list->setDefaultDropAction(Qt::MoveAction);
        box->addWidget(list);
        const QMap<QString,QString> labels{{"start","Меню NYX"},{"tasks","Окна"},
            {"space","Свободное место"},{"memory","Оперативная память"},
            {"sound","Звук"},{"clock","Часы и календарь"}};
        auto populate=[&](QStringList keys,bool reset){
            QSignalBlocker blocker(list);
            list->clear();
            for (const auto &key:keys) {
                auto item=new QListWidgetItem(Blackwall::icon(key),labels.value(key),list);
                item->setData(Qt::UserRole,key);
                item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
                if (key=="space") item->setForeground(QColor("#c6a5ff"));
                else item->setCheckState(reset || !widgets.value(key)->isHidden() ? Qt::Checked : Qt::Unchecked);
            }
        };
        auto original=order;
        QMap<QString,bool> visible;
        for (auto k:widgets.keys()) visible[k]=!widgets[k]->isHidden();
        populate(order,false);
        auto preview=[&]{
            QStringList keys;
            for (int i=0;i<list->count();++i) {
                auto item=list->item(i);
                auto key=item->data(Qt::UserRole).toString();
                keys<<key;
                if (key!="space") widgets[key]->setVisible(item->checkState()==Qt::Checked);
            }
            arrange(keys);
        };
        connect(list->model(),&QAbstractItemModel::rowsMoved,&dlg,preview);
        connect(list,&QListWidget::itemChanged,&dlg,preview);
        auto buttons=new QDialogButtonBox;
        auto reset=buttons->addButton("Сбросить",QDialogButtonBox::ResetRole);
        buttons->addButton("Отмена",QDialogButtonBox::RejectRole);
        buttons->addButton("Сохранить",QDialogButtonBox::AcceptRole)->setObjectName("save");
        box->addWidget(buttons);
        connect(reset,&QPushButton::clicked,&dlg,[&]{populate(defaults,true);preview();});
        connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        dlg.move(mapToGlobal(QPoint(qMax(0,width()-400),height()+6)));
        if (dlg.exec()==QDialog::Accepted) {
            preview();
            prefs.setValue("order",order);
            for (auto k:widgets.keys()) prefs.setValue(k,!widgets[k]->isHidden());
        } else {
            arrange(original);
            for (auto k:widgets.keys()) widgets[k]->setVisible(visible[k]);
        }
    }

    static void filterApps(QListWidget *list,QString query) {
        QListWidgetItem *first=nullptr;
        for (int i=0;i<list->count();++i) {
            auto item=list->item(i);
            bool match=item->text().contains(query.trimmed(),Qt::CaseInsensitive);
            item->setHidden(!match);
            if (match && !first) first=item;
        }
        list->setCurrentItem(first);
    }

    void launcher(QPushButton *anchor) {
        QDialog dlg(this,Qt::Popup);
        dlg.resize(qMin(width(),430),qMin(510,screen()->availableGeometry().height()));
        auto box=new QVBoxLayout(&dlg);
        box->setContentsMargins(15,13,15,14);
        box->setSpacing(10);
        box->addWidget(Blackwall::heading("Приложения"));
        auto search=new QLineEdit;
        search->setPlaceholderText("Поиск по меню «Пуск»");
        search->setClearButtonEnabled(true);
        box->addWidget(search);
        auto apps=new QListWidget;
        apps->setIconSize(QSize(22,22));
        apps->setUniformItemSizes(true);
        apps->setTextElideMode(Qt::ElideRight);
        apps->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        apps->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        QFileIconProvider provider;
        box->addWidget(apps);
        auto add=[&](QString name,QString path){
            auto icon=path.endsWith(".lnk",Qt::CaseInsensitive) ? provider.icon(QFileInfo(path)) : Blackwall::icon("tasks");
            auto item=new QListWidgetItem(icon.isNull()?Blackwall::icon("tasks"):icon,name,apps);
            item->setData(Qt::UserRole,path);
            item->setToolTip(path);
        };
        add("Проводник","explorer.exe");
        add("Терминал","wt.exe");
        add("Параметры Windows","ms-settings:");
        for (auto root:QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
            QDirIterator it(root,QStringList{"*.lnk"},QDir::Files,QDirIterator::Subdirectories);
            while (it.hasNext()) {
                auto path=it.next();
                add(QFileInfo(path).completeBaseName(),QDir::toNativeSeparators(path));
            }
        }
        apps->sortItems();
        filterApps(apps,{});
        connect(search,&QLineEdit::textChanged,&dlg,[apps](QString q){filterApps(apps,q);});
        auto run=[&](QListWidgetItem *item){
            if (!dlg.isVisible() || !item || item->isHidden()) return;
            QString path=item->data(Qt::UserRole).toString();
            dlg.accept();
            if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",path.toStdWString().c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                QMessageBox::warning(this,"NYX","Не удалось запустить "+item->text());
        };
        connect(apps,&QListWidget::itemClicked,&dlg,run);
        connect(apps,&QListWidget::itemActivated,&dlg,[&](QListWidgetItem *i){if(dlg.isVisible()) run(i);});
        connect(search,&QLineEdit::returnPressed,&dlg,[&]{run(apps->currentItem());});
        auto all=new QPushButton("Все приложения Windows   ↗");
        all->setAutoDefault(false);
        box->addWidget(all);
        connect(all,&QPushButton::clicked,&dlg,[&]{dlg.accept();launch(L"shell:AppsFolder");});
        dlg.move(mapToGlobal(QPoint(qBound(0,anchor->x(),width()-dlg.width()),height()+4)));
        search->setFocus();
        dlg.exec();
    }

    void settings(QPoint pos) {
        QMenu menu;
        menu.addSection("Панель Blackwall");
        auto customize=menu.addAction(Blackwall::icon("edit"),"Редактировать панель…");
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
        if (menu.exec(pos)==customize) editor();
    }

    void updateStats() {
        MEMORYSTATUSEX stats{sizeof(MEMORYSTATUSEX)};
        if (GlobalMemoryStatusEx(&stats))
            memory->setText(QString("RAM   %1%").arg(stats.dwMemoryLoad));
        clock->setText(QDateTime::currentDateTime().toString("dd.MM    HH:mm"));
    }

public:
    Panel() : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint) {
        setObjectName("panel");
        setAttribute(Qt::WA_ShowWithoutActivating);
        auto row = new QHBoxLayout(this);
        row->setContentsMargins(8,3,8,3);
        row->setSpacing(4);
        auto button=[&](QString label,QString key){
            auto b=new QPushButton(Blackwall::icon(key),label,this);
            b->setIconSize(QSize(18,18));
            const QMap<QString,QString> tips{{"start","Меню приложений"},{"tasks","Открытые окна"},
                {"memory","Использование памяти · Диспетчер задач"},{"sound","Параметры звука"},
                {"clock","Календарь"},{"edit","Настроить панель"}};
            b->setToolTip(tips.value(key));
            b->setAccessibleName(tips.value(key));
            widgets.insert(key,b);
            row->addWidget(b);
            b->setVisible(prefs.value(key,true).toBool());
            return b;
        };
        auto start=button("NYX","start");
        start->setObjectName("brand");
        connect(start,&QPushButton::clicked,this,[this,start]{launcher(start);});
        tasks=button("Окна","tasks");
        connect(tasks,&QPushButton::clicked,this,[this]{
            QMenu menu;
            EnumWindows(collect,reinterpret_cast<LPARAM>(&menu));
            menu.exec(tasks->mapToGlobal(QPoint(0,tasks->height())));
        });
        row->addStretch();
        memory=button("RAM","memory");
        connect(memory,&QPushButton::clicked,[]{launch(L"taskmgr.exe");});
        auto sound=button("","sound");
        connect(sound,&QPushButton::clicked,[]{launch(L"ms-settings:sound");});
        clock=button("","clock");
        clock->setObjectName("time");
        calendar.setLocale(QLocale(QLocale::Russian));
        calendar.setFirstDayOfWeek(Qt::Monday);
        calendar.setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
        calendar.setMinimumSize(330,260);
        QTextCharFormat weekend;
        weekend.setForeground(QColor("#cbaaff"));
        calendar.setWeekdayTextFormat(Qt::Saturday,weekend);
        calendar.setWeekdayTextFormat(Qt::Sunday,weekend);
        calendar.setWindowFlags(Qt::Popup);
        connect(clock,&QPushButton::clicked,this,[this]{
            calendar.setSelectedDate(QDate::currentDate());
            calendar.adjustSize();
            calendar.move(mapToGlobal(QPoint(qBound(0,clock->geometry().center().x()-calendar.width()/2,qMax(0,width()-calendar.width()-8)),height()+4)));
            calendar.show();
        });
        auto edit=button("","edit");
        arrange(prefs.value("order").toStringList());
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
                QListWidget list;
                list.addItems({"Terminal","Explorer"});
                filterApps(&list,"EXPL");
                bool ok=!Blackwall::icon("start").pixmap(32,32).isNull() && list.currentRow()==1 && list.item(0)->isHidden();
                filterApps(&list,"xyz");
                ok=ok && !list.currentItem();
                auto reverse=defaults;
                std::reverse(reverse.begin(),reverse.end());
                arrange(reverse);
                ok=ok && layout()->itemAt(0)->widget()==clock;
                arrange({"invalid"});
                ok=ok && order==defaults && layout()->count()==7;
                qApp->exit(ok && isVisible() && !grab().isNull() && !clock->text().isEmpty() ? 0 : 1);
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
    Blackwall::apply(app);
    bool smoke=app.arguments().contains("--smoke");
    QLockFile lock(QDir::temp().filePath("nyx-blackwall-panel.lock"));
    if (!smoke && !lock.tryLock(0)) return 2;
    Panel panel;
    panel.start(smoke);
    return app.exec();
}
