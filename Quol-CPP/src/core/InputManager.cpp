#include "core/InputManager.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <mutex>
#include <optional>
#include <utility>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
InputManager *g_inputManager = nullptr;

const QHash<QString, quint32> &modifierFlagMap() {
    static const QHash<QString, quint32> map = {
        {QStringLiteral("ctrl"), MOD_CONTROL},
        {QStringLiteral("control"), MOD_CONTROL},
        {QStringLiteral("shift"), MOD_SHIFT},
        {QStringLiteral("alt"), MOD_ALT},
        {QStringLiteral("win"), MOD_WIN},
        {QStringLiteral("meta"), MOD_WIN}
    };

    return map;
}

const QHash<QString, quint32> &keyMap() {
    static const QHash<QString, quint32> map = []() {
        QHash<QString, quint32> m = {
            {QStringLiteral("ctrl"), VK_CONTROL},
            {QStringLiteral("control"), VK_CONTROL},
            {QStringLiteral("shift"), VK_SHIFT},
            {QStringLiteral("alt"), VK_MENU},
            {QStringLiteral("win"), VK_LWIN},
            {QStringLiteral("meta"), VK_LWIN},

            {QStringLiteral("backtick"), VK_OEM_3},
            {QStringLiteral("grave"), VK_OEM_3},
            {QStringLiteral("tilde"), VK_OEM_3},
            {QStringLiteral("minus"), VK_OEM_MINUS},
            {QStringLiteral("dash"), VK_OEM_MINUS},
            {QStringLiteral("hyphen"), VK_OEM_MINUS},
            {QStringLiteral("equals"), VK_OEM_PLUS},
            {QStringLiteral("equal"), VK_OEM_PLUS},
            {QStringLiteral("plus"), VK_OEM_PLUS},
            {QStringLiteral("left_bracket"), VK_OEM_4},
            {QStringLiteral("right_bracket"), VK_OEM_6},
            {QStringLiteral("backslash"), VK_OEM_5},
            {QStringLiteral("semicolon"), VK_OEM_1},
            {QStringLiteral("quote"), VK_OEM_7},
            {QStringLiteral("apostrophe"), VK_OEM_7},
            {QStringLiteral("comma"), VK_OEM_COMMA},
            {QStringLiteral("period"), VK_OEM_PERIOD},
            {QStringLiteral("dot"), VK_OEM_PERIOD},
            {QStringLiteral("slash"), VK_OEM_2},
            {QStringLiteral("esc"), VK_ESCAPE},
            {QStringLiteral("escape"), VK_ESCAPE},
            {QStringLiteral("space"), VK_SPACE},
            {QStringLiteral("tab"), VK_TAB},
            {QStringLiteral("enter"), VK_RETURN},
            {QStringLiteral("return"), VK_RETURN},
            {QStringLiteral("left"), VK_LEFT},
            {QStringLiteral("right"), VK_RIGHT},
            {QStringLiteral("up"), VK_UP},
            {QStringLiteral("down"), VK_DOWN},
            {QStringLiteral("insert"), VK_INSERT},
            {QStringLiteral("delete"), VK_DELETE},
            {QStringLiteral("home"), VK_HOME},
            {QStringLiteral("end"), VK_END},
            {QStringLiteral("pageup"), VK_PRIOR},
            {QStringLiteral("pagedown"), VK_NEXT}
        };

        for (QChar ch = 'a'; ch <= 'z'; ch = QChar(ch.unicode() + 1))
            m.insert(QString(ch), static_cast<quint32>(ch.toUpper().unicode()));

        for (QChar ch = '0'; ch <= '9'; ch = QChar(ch.unicode() + 1))
            m.insert(QString(ch), static_cast<quint32>(ch.unicode()));

        for (int i = 1; i <= 12; ++i)
            m.insert(QStringLiteral("f%1").arg(i), static_cast<quint32>(VK_F1 + (i - 1)));

        return m;
    }();

    return map;
}

bool tokenToVK(const QString &key, quint32 &vk, bool &isModifierToken) {
    isModifierToken = modifierFlagMap().contains(key);
    vk = keyMap().value(key, 0);
    return vk != 0;
}

QString VKToToken(quint32 vk) {
    if (vk >= 'A' && vk <= 'Z')
        return QString(QChar(static_cast<ushort>(vk))).toLower();

    if (vk >= '0' && vk <= '9')
        return QString(QChar(static_cast<ushort>(vk)));

    if (vk >= VK_F1 && vk <= VK_F12)
        return QStringLiteral("f%1").arg(static_cast<int>(vk - VK_F1 + 1));

    static const QHash<quint32, QString> map = {
        {VK_BACK, QStringLiteral("backspace")},
        {VK_TAB, QStringLiteral("tab")},
        {VK_RETURN, QStringLiteral("enter")},
        {VK_PAUSE, QStringLiteral("pause")},
        {VK_CAPITAL, QStringLiteral("caps_lock")},
        {VK_ESCAPE, QStringLiteral("esc")},
        {VK_SPACE, QStringLiteral("space")},
        {VK_PRIOR, QStringLiteral("pageup")},
        {VK_NEXT, QStringLiteral("pagedown")},
        {VK_END, QStringLiteral("end")},
        {VK_HOME, QStringLiteral("home")},
        {VK_LEFT, QStringLiteral("left")},
        {VK_UP, QStringLiteral("up")},
        {VK_RIGHT, QStringLiteral("right")},
        {VK_DOWN, QStringLiteral("down")},
        {VK_SNAPSHOT, QStringLiteral("print_screen")},
        {VK_INSERT, QStringLiteral("insert")},
        {VK_DELETE, QStringLiteral("delete")},
        {VK_NUMPAD0, QStringLiteral("0")},
        {VK_NUMPAD1, QStringLiteral("1")},
        {VK_NUMPAD2, QStringLiteral("2")},
        {VK_NUMPAD3, QStringLiteral("3")},
        {VK_NUMPAD4, QStringLiteral("4")},
        {VK_NUMPAD5, QStringLiteral("5")},
        {VK_NUMPAD6, QStringLiteral("6")},
        {VK_NUMPAD7, QStringLiteral("7")},
        {VK_NUMPAD8, QStringLiteral("8")},
        {VK_NUMPAD9, QStringLiteral("9")},
        {VK_MULTIPLY, QStringLiteral("*")},
        {VK_ADD, QStringLiteral("+")},
        {VK_SUBTRACT, QStringLiteral("-")},
        {VK_DECIMAL, QStringLiteral(".")},
        {VK_DIVIDE, QStringLiteral("/")},
        {VK_OEM_1, QStringLiteral("semicolon")},
        {VK_OEM_PLUS, QStringLiteral("equals")},
        {VK_OEM_COMMA, QStringLiteral("comma")},
        {VK_OEM_MINUS, QStringLiteral("minus")},
        {VK_OEM_PERIOD, QStringLiteral("period")},
        {VK_OEM_2, QStringLiteral("slash")},
        {VK_OEM_3, QStringLiteral("backtick")},
        {VK_OEM_4, QStringLiteral("left_bracket")},
        {VK_OEM_5, QStringLiteral("backslash")},
        {VK_OEM_6, QStringLiteral("right_bracket")},
        {VK_OEM_7, QStringLiteral("quote")},
        {VK_SHIFT, QStringLiteral("shift")},
        {VK_LSHIFT, QStringLiteral("shift")},
        {VK_RSHIFT, QStringLiteral("shift_r")},
        {VK_CONTROL, QStringLiteral("ctrl")},
        {VK_LCONTROL, QStringLiteral("ctrl")},
        {VK_RCONTROL, QStringLiteral("ctrl_r")},
        {VK_MENU, QStringLiteral("alt")},
        {VK_LMENU, QStringLiteral("alt")},
        {VK_RMENU, QStringLiteral("alt_r")}
    };

    return map.value(vk);
}

QStringList splitCombo(const QString &combo) {
    QStringList parts;
    for (const QString &token : combo.toLower().split('+', Qt::SkipEmptyParts)) {
        if (const QString key = token.trimmed(); !key.isEmpty())
            parts.append(key);
    }
    return parts;
}

bool isModifierDown(quint32 modifiers) {
    const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    return (!(modifiers & MOD_CONTROL) || down(VK_CONTROL)) && (!(modifiers & MOD_SHIFT) || down(VK_SHIFT))
           && (!(modifiers & MOD_ALT) || down(VK_MENU)) && (!(modifiers & MOD_WIN) || down(VK_LWIN) || down(VK_RWIN));
}

bool isVirtualKeyDown(quint32 vk) {
    return (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
}

std::optional<InputManager::MouseEvent::Type> mouseEventType(unsigned long wParam, int wheelDelta) {
    switch (wParam) {
        case WM_MOUSEMOVE:
            return InputManager::MouseEvent::Type::Move;
        case WM_LBUTTONDOWN:
            return InputManager::MouseEvent::Type::LeftDown;
        case WM_LBUTTONUP:
            return InputManager::MouseEvent::Type::LeftUp;
        case WM_RBUTTONDOWN:
            return InputManager::MouseEvent::Type::RightDown;
        case WM_RBUTTONUP:
            return InputManager::MouseEvent::Type::RightUp;
        case WM_MBUTTONDOWN:
            return InputManager::MouseEvent::Type::MiddleDown;
        case WM_MBUTTONUP:
            return InputManager::MouseEvent::Type::MiddleUp;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            return wheelDelta > 0 ? InputManager::MouseEvent::Type::WheelUp : InputManager::MouseEvent::Type::WheelDown;
        default:
            return std::nullopt;
    }
}

LRESULT CALLBACK keyboardHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (!g_inputManager || nCode < 0)
        return CallNextHookEx(nullptr, nCode, wParam, lParam);

    const auto *data = reinterpret_cast<KBDLLHOOKSTRUCT *>(lParam);
    if (!data)
        return CallNextHookEx(nullptr, nCode, wParam, lParam);

    const bool injected = (data->flags & LLKHF_INJECTED) != 0;
    if (g_inputManager->handleKeyEvent(static_cast<unsigned long>(wParam), data->vkCode, injected))
        return 1;

    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

LRESULT CALLBACK mouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (!g_inputManager || nCode < 0)
        return CallNextHookEx(nullptr, nCode, wParam, lParam);

    const auto *data = reinterpret_cast<MSLLHOOKSTRUCT *>(lParam);
    if (!data)
        return CallNextHookEx(nullptr, nCode, wParam, lParam);

    const bool isWheel = wParam == WM_MOUSEWHEEL || wParam == WM_MOUSEHWHEEL;
    const int wheelDelta = isWheel ? static_cast<int>(static_cast<short>(HIWORD(data->mouseData))) : 0;
    g_inputManager->handleMouseEvent(static_cast<unsigned long>(wParam), data->pt.x, data->pt.y, wheelDelta);
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

void sendVirtualKey(quint32 vk, bool isDown) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = static_cast<WORD>(vk);
    input.ki.dwFlags = isDown ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}

// Listener stores are copy-on-write: writers clone under the lock, readers take
// a snapshot without blocking the hook thread.
template <typename Callback>
QString publishListener(
    std::shared_ptr<const QHash<QString, Callback>> &store,
    std::shared_mutex &mutex,
    const QString &id,
    Callback callback
) {
    std::lock_guard lock(mutex);
    auto next = std::make_shared<QHash<QString, Callback>>(*store);
    next->insert(id, std::move(callback));
    store = std::move(next);
    return id;
}

template <typename Callback>
void removeListener(
    std::shared_ptr<const QHash<QString, Callback>> &store, std::shared_mutex &mutex, const QString &id
) {
    std::lock_guard lock(mutex);
    auto next = std::make_shared<QHash<QString, Callback>>(*store);
    if (next->remove(id) == 0)
        return;
    store = std::move(next);
}
}  // namespace

InputManager::InputManager(QObject *parent)
    : QObject(parent)
    , m_keyListeners(std::make_shared<QHash<QString, KeyCallback>>())
    , m_mouseListeners(std::make_shared<QHash<QString, MouseCallback>>()) {
}

InputManager::~InputManager() {
    // Skip explicit Win32 cleanup (UnhookWindowsHookEx / UnregisterHotKey).
    // The OS removes all hooks and registered hotkeys when the process exits,
    // and doing it synchronously here causes noticeable shutdown lag because
    // UnhookWindowsHookEx blocks until any in-progress hook callback finishes.
    m_hotkeys.clear();
    m_nativeToId.clear();
    m_keyListeners.reset();
    m_keyRemaps.clear();
    m_mouseListeners.reset();
    g_inputManager = nullptr;
}

QString InputManager::nextId() {
    return QStringLiteral("im_%1").arg(++m_idCounter);
}

void InputManager::start() {
    if (m_running)
        return;

    m_running = true;
    g_inputManager = this;

    // Low-level hooks are serviced by the thread that installs them. Defer the
    // install to the next event-loop pass so a busy startup (plugin loading,
    // window creation) doesn't starve the hooks and lag the mouse system-wide.
    QMetaObject::invokeMethod(this, &InputManager::installHooks, Qt::QueuedConnection);
}

void InputManager::installHooks() {
    if (!m_running || m_keyboardHook)
        return;

    QCoreApplication::instance()->installNativeEventFilter(this);
    m_keyboardHook = SetWindowsHookEx(WH_KEYBOARD_LL, keyboardHookProc, nullptr, 0);
    m_mouseHook = SetWindowsHookEx(WH_MOUSE_LL, mouseHookProc, nullptr, 0);
}

void InputManager::stop() {
    if (!m_running)
        return;

    for (const auto &hotkey : std::as_const(m_hotkeys))
        UnregisterHotKey(nullptr, hotkey.nativeId);

    m_hotkeys.clear();
    m_nativeToId.clear();
    {
        std::lock_guard lock(m_listenerMutex);
        m_keyListeners = std::make_shared<QHash<QString, KeyCallback>>();
        m_mouseListeners = std::make_shared<QHash<QString, MouseCallback>>();
    }
    m_keyRemaps.clear();

    QCoreApplication::instance()->removeNativeEventFilter(this);

    // Null g_inputManager first so any in-flight hook callbacks bail immediately.
    g_inputManager = nullptr;
    // Discard any invokeMethod lambdas queued by handleMouseEvent/handleKeyEvent
    // that haven't run yet, to prevent draining hundreds of stale events on exit.
    QCoreApplication::instance()->removePostedEvents(this);
    if (m_keyboardHook) {
        UnhookWindowsHookEx(reinterpret_cast<HHOOK>(m_keyboardHook));
        m_keyboardHook = nullptr;
    }
    if (m_mouseHook) {
        UnhookWindowsHookEx(reinterpret_cast<HHOOK>(m_mouseHook));
        m_mouseHook = nullptr;
    }

    m_running = false;
}

QString InputManager::addHotkey(const QString &combo, std::function<void()> callback, bool suppressed) {
    quint32 registerModifiers = 0;
    quint32 vk = 0;
    quint32 requiredModifiers = 0;
    QList<quint32> requiredKeys;

    if (!parseHotkey(combo, registerModifiers, vk, requiredModifiers, requiredKeys))
        return {};

    start();

    constexpr int kMinNativeId = 1;
    constexpr int kMaxNativeId = 0xBFFF;
    int nativeId = std::max(kMinNativeId, static_cast<int>(qHash(combo.toLower()) % kMaxNativeId));

    const QString id = nextId();
    for (int attempts = 0; attempts < kMaxNativeId; ++attempts) {
        if (!m_nativeToId.contains(nativeId) && RegisterHotKey(nullptr, nativeId, registerModifiers, vk)) {
            m_hotkeys.insert(
                id,
                {
                    .nativeId = nativeId,
                    .combo = combo.toLower(),
                    .registerModifiers = registerModifiers,
                    .vk = vk,
                    .requiredModifiers = requiredModifiers,
                    .requiredKeys = requiredKeys,
                    .suppressed = suppressed,
                    .callback = std::move(callback),
                }
            );
            m_nativeToId.insert(nativeId, id);
            return id;
        }
        nativeId = nativeId == kMaxNativeId ? kMinNativeId : nativeId + 1;
    }
    return {};
}

void InputManager::removeHotkey(const QString &id) {
    const HotkeyEntry entry = m_hotkeys.take(id);
    if (entry.nativeId == 0)
        return;

    UnregisterHotKey(nullptr, entry.nativeId);
    m_nativeToId.remove(entry.nativeId);
}

QString InputManager::addKeyListener(KeyCallback callback) {
    start();
    return publishListener(m_keyListeners, m_listenerMutex, nextId(), std::move(callback));
}

void InputManager::removeKeyListener(const QString &id) {
    removeListener(m_keyListeners, m_listenerMutex, id);
}

QString InputManager::addKeyRemap(const QString &srcKey, const QString &dstCombo) {
    quint32 vk = 0;
    bool isModifier = false;
    if (!tokenToVK(srcKey.trimmed().toLower(), vk, isModifier))
        return {};

    start();
    const QString id = nextId();
    m_keyRemaps.insert(id, {.srcVk = vk, .dstCombo = dstCombo.trimmed().toLower()});
    return id;
}

void InputManager::removeKeyRemap(const QString &id) {
    m_keyRemaps.remove(id);
}

QString InputManager::addMouseListener(MouseCallback callback) {
    start();
    return publishListener(m_mouseListeners, m_listenerMutex, nextId(), std::move(callback));
}

void InputManager::removeMouseListener(const QString &id) {
    removeListener(m_mouseListeners, m_listenerMutex, id);
}

void InputManager::sendKeys(const QString &combo) {
    sendPress(combo);
    sendRelease(combo);
}

void InputManager::sendPress(const QString &combo) {
    for (const QString &token : splitCombo(combo)) {
        quint32 vk = 0;
        bool isModifier = false;
        if (tokenToVK(token, vk, isModifier))
            sendVirtualKey(vk, true);
    }
}

void InputManager::sendRelease(const QString &combo) {
    const QStringList keys = splitCombo(combo);
    for (int i = keys.size() - 1; i >= 0; --i) {
        quint32 vk = 0;
        bool isModifier = false;
        if (tokenToVK(keys.at(i), vk, isModifier))
            sendVirtualKey(vk, false);
    }
}

bool InputManager::nativeEventFilter(const QByteArray &, void *message, qintptr *result) {
    const auto *msg = static_cast<MSG *>(message);
    if (!msg || msg->message != WM_HOTKEY)
        return false;

    const auto idIt = m_nativeToId.constFind(static_cast<int>(msg->wParam));
    if (idIt == m_nativeToId.cend())
        return false;

    const auto hotkeyIt = m_hotkeys.constFind(idIt.value());
    if (hotkeyIt == m_hotkeys.cend())
        return false;

    const HotkeyEntry &hotkey = *hotkeyIt;
    if (!isModifierDown(hotkey.requiredModifiers))
        return false;

    for (quint32 requiredVk : hotkey.requiredKeys) {
        if (!isVirtualKeyDown(requiredVk))
            return false;
    }

    if (hotkey.callback)
        hotkey.callback();

    if (!hotkey.suppressed)
        return false;

    if (result)
        *result = 0;
    return true;
}

bool InputManager::parseHotkey(
    const QString &combo,
    quint32 &registerModifiers,
    quint32 &vk,
    quint32 &requiredModifiers,
    QList<quint32> &requiredKeys
) const {
    const QStringList parts = splitCombo(combo);
    if (parts.isEmpty())
        return false;

    registerModifiers = 0;
    vk = 0;
    requiredModifiers = 0;
    requiredKeys.clear();

    const int triggerIndex = parts.size() - 1;

    quint32 triggerVk = 0;
    bool triggerIsModifier = false;
    if (!tokenToVK(parts.at(triggerIndex), triggerVk, triggerIsModifier))
        return false;
    vk = triggerVk;

    for (int i = 0; i < triggerIndex; ++i) {
        quint32 tokenVk = 0;
        bool isModifierToken = false;
        if (!tokenToVK(parts.at(i), tokenVk, isModifierToken))
            return false;

        if (isModifierToken) {
            const quint32 mod = modifierFlagMap().value(parts.at(i));
            registerModifiers |= mod;
            requiredModifiers |= mod;
        } else {
            requiredKeys.append(tokenVk);
        }
    }

    if (triggerIsModifier) {
        requiredModifiers |= modifierFlagMap().value(parts.at(triggerIndex));
        registerModifiers &= ~modifierFlagMap().value(parts.at(triggerIndex));
    }

    requiredKeys.removeAll(vk);
    std::sort(requiredKeys.begin(), requiredKeys.end());
    requiredKeys.erase(std::unique(requiredKeys.begin(), requiredKeys.end()), requiredKeys.end());

    return vk != 0;
}

bool InputManager::handleKeyEvent(unsigned long wParam, quint32 vkCode, bool injected) {
    // Skip injected key events (produced by sendKeys/sendPress/sendRelease)
    // so they don't re-trigger remaps or key listeners.
    if (injected)
        return false;

    const bool pressed = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
    if (!pressed && wParam != WM_KEYUP && wParam != WM_SYSKEYUP)
        return false;

    const QString key = VKToToken(vkCode).toLower();
    if (key.isEmpty())
        return false;

    // Key remaps are handled at WH_KEYBOARD_LL level so plain keys (no modifier)
    // are supported. Only fire on press; inject dst and suppress src.
    if (pressed) {
        for (const auto &remap : std::as_const(m_keyRemaps)) {
            if (remap.srcVk == vkCode) {
                sendKeys(remap.dstCombo);
                return true;
            }
        }
    }

    const auto listeners = m_keyListeners;
    for (const auto &callback : *listeners)
        callback(key, pressed);

    return false;
}

void InputManager::handleMouseEvent(unsigned long wParam, long x, long y, int wheelDelta) {
    const auto type = mouseEventType(wParam, wheelDelta);
    if (!type)
        return;

    const MouseEvent evt{
        .type = *type,
        .globalPos = QPoint(static_cast<int>(x), static_cast<int>(y)),
        .wheelDelta = wheelDelta,
    };

    const auto listeners = m_mouseListeners;
    for (const auto &callback : *listeners)
        callback(evt);
}
