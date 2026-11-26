#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QString>
#include <QStringList>

class QWidget;
class QAbstractAnimation;

/// Manages show/hide transitions for a set of tracked windows.
class TransitionManager : public QObject {
    Q_OBJECT

public:
    enum class Type { None, Fade, SlideLeft, SlideRight, SlideUp, SlideDown, RandSlide };

    explicit TransitionManager(const QString &type, QObject *parent = nullptr);
    ~TransitionManager() override;

    // Config-facing names, in the same order as Type.
    static const QStringList &names();

    void addWindow(QWidget *window);
    void removeWindow(QWidget *window);
    void toggleAll();
    bool isHidden() const;
    void setType(const QString &type);

private:
    enum class Dir { Left, Right, Up, Down };

    struct Entry {
        QWidget *window = nullptr;
        QPoint savedPos;
    };

    void doTransition(Entry &entry, bool hide);
    QAbstractAnimation *createSlideAnimation(QWidget *w, const QPoint &target, Dir dir, bool isHide);
    static QPoint offScreenPos(QWidget *w, const QPoint &from, Dir dir);
    void stopAnimation(QWidget *w);
    static Type parseType(const QString &type);
    static Dir randomSlideDir();

    Type m_type = Type::None;
    QList<Entry> m_windows;
    QHash<QWidget *, QAbstractAnimation *> m_activeAnimations;
    bool m_hidden = false;
};
