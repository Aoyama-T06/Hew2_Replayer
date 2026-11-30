// =====================================================================
//  Input.cpp ― キー割り当て
// =====================================================================
#include "Input.h"

namespace {

// Windowsの仮想キーコード（windows.h を読み込まずに済むように数値で書く）
enum : int {
    VK_ENTER_ = 0x0D, VK_SHIFT_ = 0x10, VK_ESC_ = 0x1B, VK_SPACE_ = 0x20,
    VK_LEFT_ = 0x25, VK_UP_ = 0x26, VK_RIGHT_ = 0x27, VK_DOWN_ = 0x28,
    VK_F1_ = 0x70, VK_F2_ = 0x71,
};

// [操作][割り当てキー]（0 は未使用）。並びは enum class Key と同じ順番
const int kBindings[static_cast<int>(Key::Count)][4] = {
    /* Up       */ { 'W', VK_UP_,    0, 0 },
    /* Down     */ { 'S', VK_DOWN_,  0, 0 },
    /* Left     */ { 'A', VK_LEFT_,  0, 0 },
    /* Right    */ { 'D', VK_RIGHT_, 0, 0 },
    /* Shoot    */ { VK_SPACE_, 'Z', 'J', 0 },
    /* Lock     */ { VK_SHIFT_, 'X', 'K', 0 },
    /* Confirm  */ { VK_SPACE_, VK_ENTER_, 'Z', 'J' },
    /* Pause    */ { VK_ESC_, 'P', 0, 0 },
    /* Retry    */ { 'R', 0, 0, 0 },
    /* Title    */ { 'T', 0, 0, 0 },
    /* DebugHit */ { VK_F1_, 0, 0, 0 },
    /* DebugGod */ { VK_F2_, 0, 0, 0 },
};

bool Valid(int vk) { return vk > 0 && vk < 256; }

} // namespace

void Input::OnKeyDown(int vk) {
    if (!Valid(vk)) return;
    if (!m_down[vk]) m_pressed[vk] = true;   // キーリピートは無視
    m_down[vk] = true;
}

void Input::OnKeyUp(int vk) {
    if (!Valid(vk)) return;
    m_down[vk] = false;
}

void Input::Clear() {
    for (int i = 0; i < 256; ++i) { m_down[i] = false; m_pressed[i] = false; }
}

bool Input::Down(Key k) const {
    for (int vk : kBindings[static_cast<int>(k)]) if (Valid(vk) && m_down[vk]) return true;
    return false;
}

bool Input::Pressed(Key k) const {
    for (int vk : kBindings[static_cast<int>(k)]) if (Valid(vk) && m_pressed[vk]) return true;
    return false;
}

void Input::EndUpdate() {
    for (int i = 0; i < 256; ++i) m_pressed[i] = false;
}
