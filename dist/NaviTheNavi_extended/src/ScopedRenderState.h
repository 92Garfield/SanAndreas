#pragma once

#include <plugin.h>

// Sets a render state and puts the old value back at the end of the scope.
class ScopedRenderState {
public:
    ScopedRenderState(RwRenderState state, void* value) : m_state(state) {
        RwRenderStateGet(m_state, &m_previous);
        RwRenderStateSet(m_state, value);
    }
    ~ScopedRenderState() { RwRenderStateSet(m_state, m_previous); }
    ScopedRenderState(const ScopedRenderState&) = delete;
    ScopedRenderState& operator=(const ScopedRenderState&) = delete;

private:
    RwRenderState m_state;
    void* m_previous = nullptr;
};
