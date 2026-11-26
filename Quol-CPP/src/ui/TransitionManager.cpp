#include "ui/TransitionManager.hpp"

#include <QAbstractAnimation>
#include <QGuiApplication>
#include <QLatin1StringView>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QRandomGenerator>
#include <QScreen>
#include <QVariant>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace {
struct TransitionName {
    TransitionManager::Type type;
    const char *name;
};

constexpr TransitionName kTransitionNames[] = {
    {TransitionManager::Type::None, "none"},
    {TransitionManager::Type::Fade, "fade"},
    {TransitionManager::Type::SlideLeft, "slide-left"},
    {TransitionManager::Type::SlideRight, "slide-right"},
    {TransitionManager::Type::SlideUp, "slide-up"},
    {TransitionManager::Type::SlideDown, "slide-down"},
    {TransitionManager::Type::RandSlide, "rand-slide"},
};

QPropertyAnimation *animate(QWidget *w, const char *property, const QVariant &from, const QVariant &to) {
    auto *animation = new QPropertyAnimation(w, property);
    animation->setDuration(200);
    animation->setStartValue(from);
    animation->setEndValue(to);
    return animation;
}
}  // namespace

TransitionManager::TransitionManager(const QString &type, QObject *parent) : QObject(parent) {
    setType(type);
}

TransitionManager::~TransitionManager() = default;

const QStringList &TransitionManager::names() {
    static const QStringList list = [] {
        QStringList result;
        for (const auto &entry : kTransitionNames)
            result << QString::fromLatin1(entry.name);
        return result;
    }();
    return list;
}

TransitionManager::Type TransitionManager::parseType(const QString &type) {
    const QString name = type.trimmed().toLower();
    for (const auto &entry : kTransitionNames) {
        if (name == QLatin1StringView(entry.name))
            return entry.type;
    }
    return Type::None;
}

TransitionManager::Dir TransitionManager::randomSlideDir() {
    static constexpr std::array kDirs{Dir::Left, Dir::Right, Dir::Up, Dir::Down};
    return kDirs[QRandomGenerator::global()->bounded(static_cast<int>(kDirs.size()))];
}

void TransitionManager::setType(const QString &type) {
    m_type = parseType(type);
}

void TransitionManager::addWindow(QWidget *window) {
    m_windows.append({.window = window, .savedPos = window->pos()});
}

void TransitionManager::removeWindow(QWidget *window) {
    const auto it = std::ranges::find(m_windows, window, &Entry::window);
    if (it == m_windows.end())
        return;

    stopAnimation(window);
    m_windows.removeAt(it - m_windows.begin());
}

bool TransitionManager::isHidden() const {
    return m_hidden;
}

void TransitionManager::toggleAll() {
    m_hidden = !m_hidden;
    for (auto &entry : m_windows) {
        if (m_hidden && !m_activeAnimations.contains(entry.window))
            entry.savedPos = entry.window->pos();
        doTransition(entry, m_hidden);
    }
}

QPoint TransitionManager::offScreenPos(QWidget *w, const QPoint &from, Dir dir) {
    const QScreen *screen = QGuiApplication::primaryScreen();
    const QRect area = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);

    switch (dir) {
        case Dir::Left:
            return {area.left() - w->width() - 30, from.y()};
        case Dir::Right:
            return {area.right() + 31, from.y()};
        case Dir::Up:
            return {from.x(), area.top() - w->height() - 30};
        case Dir::Down:
            return {from.x(), area.bottom() + 31};
    }
    return from;
}

QAbstractAnimation *TransitionManager::createSlideAnimation(QWidget *w, const QPoint &target, Dir dir, bool isHide) {
    auto *group = new QParallelAnimationGroup;

    if (isHide) {
        group->addAnimation(animate(w, "pos", target, offScreenPos(w, target, dir)));
        group->addAnimation(animate(w, "windowOpacity", 1.0, 0.0));
        QObject::connect(group, &QAbstractAnimation::finished, w, [w, target]() {
            w->hide();
            w->move(target);
            w->setWindowOpacity(1.0);
        });
        return group;
    }

    w->move(offScreenPos(w, target, dir));
    w->setWindowOpacity(0.0);
    w->show();
    group->addAnimation(animate(w, "pos", w->pos(), target));
    group->addAnimation(animate(w, "windowOpacity", 0.0, 1.0));
    return group;
}

void TransitionManager::doTransition(Entry &entry, bool hide) {
    QWidget *w = entry.window;
    stopAnimation(w);

    const Type type = m_type;
    QAbstractAnimation *anim = nullptr;

    switch (type) {
        case Type::Fade: {
            if (!hide) {
                w->setWindowOpacity(0.0);
                w->move(entry.savedPos);
                w->show();
            }
            auto *fade = animate(w, "windowOpacity", hide ? 1.0 : 0.0, hide ? 0.0 : 1.0);
            if (hide)
                QObject::connect(fade, &QAbstractAnimation::finished, w, &QWidget::hide);
            anim = fade;
            break;
        }
        case Type::SlideLeft:
        case Type::SlideRight:
        case Type::SlideUp:
        case Type::SlideDown: {
            // Slide* enum order matches Dir order.
            const auto dir = static_cast<Dir>(std::to_underlying(type) - std::to_underlying(Type::SlideLeft));
            anim = createSlideAnimation(w, entry.savedPos, dir, hide);
            break;
        }
        case Type::RandSlide:
            anim = createSlideAnimation(w, entry.savedPos, randomSlideDir(), hide);
            break;
        default:
            if (hide) {
                w->hide();
                return;
            }
            w->move(entry.savedPos);
            w->show();
            return;
    }

    m_activeAnimations.insert(w, anim);
    QObject::connect(anim, &QAbstractAnimation::finished, this, [this, w, anim]() {
        if (m_activeAnimations.value(w) != anim)
            return;
        m_activeAnimations.remove(w);
        anim->deleteLater();
    });
    anim->start();
}

void TransitionManager::stopAnimation(QWidget *w) {
    QAbstractAnimation *anim = m_activeAnimations.take(w);
    if (!anim)
        return;

    anim->stop();
    anim->deleteLater();
    w->setWindowOpacity(1.0);
}
