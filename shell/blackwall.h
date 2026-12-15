#pragma once
#include <QtWidgets>

namespace Blackwall {
inline QIcon icon(QString name) {
    QIcon result;
    for (int size : {16,20,24,32,40,48,64}) {
        QPixmap pix(size,size);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(size/24.,size/24.);
        QColor ink(name=="start" || name=="memory" ? "#bc9bff" : "#dfdce9");
        p.setPen(QPen(ink,1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if (name=="start") {
            p.setBrush(ink);
            p.setPen(Qt::NoPen);
            p.drawPolygon(QPolygonF{{2,20},{2,4},{6,4},{18,16},{18,4},{22,4},{22,20},{18,20},{6,8},{6,20}});
        } else if (name=="tasks") {
            p.drawRoundedRect(QRectF(3,4,18,16),2,2);
            p.drawLine(3,9,21,9); p.drawLine(10,9,10,20);
        } else if (name=="sound") {
            p.drawPolygon(QPolygonF{{3,9},{7,9},{12,5},{12,19},{7,15},{3,15}});
            p.drawArc(QRectF(8,7,10,10),-45*16,90*16);
            p.drawArc(QRectF(4,3,18,18),-45*16,90*16);
        } else if (name=="memory") {
            p.drawRoundedRect(QRectF(2,6,20,11),2,2);
            for (int x : {6,10,14,18}) {p.drawLine(x,10,x,13);p.drawLine(x,17,x,19);}
        } else if (name=="clock") {
            p.drawEllipse(QRectF(3,3,18,18)); p.drawLine(12,7,12,12); p.drawLine(12,12,16,14);
        } else if (name=="space") {
            p.drawLine(3,12,21,12);
            for (int y : {8,16}) {p.drawLine(3,12,7,y);p.drawLine(21,12,17,y);}
        } else {
            for (int y : {6,12,18}) {
                int x=y==12?15:9;
                p.drawLine(3,y,x-2,y); p.drawLine(x+2,y,21,y);
                p.drawEllipse(QPointF(x,y),2,2);
            }
        }
        p.end();
        result.addPixmap(pix);
    }
    return result;
}

inline QLabel *heading(QString title) {
    auto h=new QLabel(title);
    h->setObjectName("heading");
    return h;
}

inline void apply(QApplication &app) {
    app.setStyle("Fusion");
    QPalette pal;
    pal.setColor(QPalette::Window,QColor("#22232b"));
    pal.setColor(QPalette::Base,QColor("#191a21"));
    pal.setColor(QPalette::AlternateBase,QColor("#262730"));
    pal.setColor(QPalette::Button,QColor("#30313c"));
    for (auto role : {QPalette::Text,QPalette::ButtonText,QPalette::WindowText}) {
        pal.setColor(role,QColor("#eeeef6"));
        pal.setColor(QPalette::Disabled,role,QColor("#9393a6"));
    }
    pal.setColor(QPalette::Highlight,QColor("#624693"));
    pal.setColor(QPalette::HighlightedText,Qt::white);
    pal.setColor(QPalette::PlaceholderText,QColor("#a3a3b6"));
    app.setPalette(pal);
    app.setStyleSheet(R"(
        QWidget {font:10pt "Segoe UI";}
        QWidget#panel {background:#191a21; border-bottom:1px solid #393944;}
        QDialog, QMenu, QCalendarWidget {background:#22232b; border:1px solid #454553;}
        QLabel#heading {font:600 14pt "Segoe UI"; color:#f3f1fa; padding:4px 2px 6px;}
        QLabel#hint {color:#bcbccd; padding-bottom:6px;}
        QPushButton, QToolButton {background:#30313c; border:1px solid #454553; border-radius:5px; padding:6px 12px;}
        QWidget#panel QPushButton {background:transparent; border:1px solid transparent; padding:2px 8px;}
        QWidget#panel QPushButton#brand {color:#c6a9ff; font-weight:600;}
        QWidget#panel QPushButton#time {font-weight:600;}
        QPushButton#save {background:#bd9aff; color:#211733; border-color:#bd9aff; font-weight:600;}
        QPushButton#save:hover {background:#d1baff;}
        QPushButton:hover, QToolButton:hover, QWidget#panel QPushButton:hover {background:#373442; border-color:#73618f;}
        QPushButton:focus, QToolButton:focus {border-color:#bf9fff;}
        QPushButton:pressed, QWidget#panel QPushButton:pressed {background:#503b6b;}
        QMenu {padding:5px;}
        QMenu::item {padding:6px 28px 6px 10px; border-radius:4px;}
        QMenu::item:selected, QListWidget::item:selected {background:#493866; color:#faf6ff;}
        QMenu::separator {height:1px; background:#41414d; margin:5px 8px;}
        QLineEdit, QListWidget {background:#191a21; border:1px solid #41414e; border-radius:6px; padding:5px;}
        QLineEdit {padding:8px 10px;}
        QLineEdit:focus,QListWidget:focus {border-color:#b294ee;}
        QListWidget::item {padding:6px 7px; border-radius:4px;}
        QListWidget::item:hover:!selected {background:#31303d;}
        QListWidget::indicator {width:16px; height:16px;}
        QScrollBar:vertical {width:12px; background:transparent; margin:2px;}
        QScrollBar::handle:vertical {background:#676477; min-height:30px; border-radius:4px;}
        QScrollBar::handle:vertical:hover {background:#bc9bff;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
        QCalendarWidget QWidget#qt_calendar_navigationbar {background:#2c2938; padding:4px;}
        QCalendarWidget QToolButton {background:transparent; border:none; font-weight:600; padding:7px;}
        QCalendarWidget QToolButton:hover {background:#493866;}
        QCalendarWidget QAbstractItemView {background:#22232b; selection-background-color:#704ca8; outline:none;}
        QToolTip {color:#f2effb; background:#302e3a; padding:5px; border:1px solid #56516a;}
    )");
}
}
