#include "ui/TitleBar.hpp"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>

namespace {
QPushButton *makeButton(
    QWidget *parent, const QString &iconName, const QString &tooltip, const QString &objectName = QString()
) {
    auto *button = new QPushButton(parent);
    button->setToolTip(tooltip);
    button->setVisible(false);
    button->setCursor(Qt::PointingHandCursor);
    button->setFixedSize(24, 24);
    if (!objectName.isEmpty())
        button->setObjectName(objectName);
    button->setIcon(
        QIcon(QCoreApplication::applicationDirPath() + QStringLiteral("/plugins/quol/res/img/") + iconName)
    );
    return button;
}

void setButtonAction(QPushButton *button, const std::function<void()> &action) {
    button->setVisible(true);
    QObject::disconnect(button, &QPushButton::clicked, nullptr, nullptr);
    QObject::connect(button, &QPushButton::clicked, button, [action]() {
        if (action)
            action();
    });
}
}  // namespace

TitleBar::TitleBar(QWidget *window, const QString &title, QWidget *parent) : QFrame(parent), m_window(window) {
    setObjectName("title-bar");
    setFixedHeight(36);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 0, 8, 0);

    m_titleLabel = new QLabel(title, this);
    layout->addWidget(m_titleLabel, 1);

    m_configBtn = makeButton(this, QStringLiteral("config.svg"), QStringLiteral("Open config"));
    layout->addWidget(m_configBtn);

    m_closeBtn = makeButton(this, QStringLiteral("close.svg"), QStringLiteral("Close"), QStringLiteral("close-btn"));
    layout->addWidget(m_closeBtn);
}

void TitleBar::setTitle(const QString &title) {
    m_titleLabel->setText(title);
}

void TitleBar::setConfigAction(const std::function<void()> &onClick) {
    setButtonAction(m_configBtn, onClick);
}

void TitleBar::setCloseAction(const std::function<void()> &onClick) {
    setButtonAction(m_closeBtn, onClick);
}

void TitleBar::setDragReleaseAction(const std::function<void()> &onRelease) {
    m_onDragRelease = onRelease;
}

void TitleBar::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_dragOffset = event->globalPosition().toPoint() - m_window->pos();
        m_dragging = true;
        m_window->setWindowOpacity(0.8);
    }
    event->accept();
}

void TitleBar::mouseMoveEvent(QMouseEvent *event) {
    if (m_dragging && (event->buttons() & Qt::LeftButton))
        m_window->move(event->globalPosition().toPoint() - m_dragOffset);
    event->accept();
}

void TitleBar::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        m_window->setWindowOpacity(1.0);
        if (m_onDragRelease)
            m_onDragRelease();
    }
    event->accept();
}
