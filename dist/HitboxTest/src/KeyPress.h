#pragma once

#include <plugin.h>

// Reports a key once each time it goes down. Ask exactly once per frame.
class KeyPress {
public:
    explicit KeyPress(int key) : m_key(key) {}

    bool IsNew() {
        const bool wasDown = m_isDown;
        m_isDown = plugin::KeyPressed(m_key);
        return m_isDown && !wasDown;
    }

private:
    int m_key;
    bool m_isDown = false;
};
