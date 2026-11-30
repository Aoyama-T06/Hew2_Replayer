#pragma once
// =====================================================================
//  Input.h ― キーボード入力（キーボードのみで遊ぶ）
//  1つの操作に複数のキーを割り当てられる（割り当ては Input.cpp）
// =====================================================================

enum class Key {
    Up, Down, Left, Right,   // 移動
    Shoot,                   // 射撃（押しっぱなしで3連射を繰り返す）
    Lock,                    // 押している間、向きを固定（後ろ向きに撃ちながら逃げる等）
    Confirm,                 // 決定
    Pause,                   // ポーズ／戻る
    Retry,                   // やり直す
    Title,                   // タイトルへ
    DebugHit,                // 当たり判定の表示（調整用）
    DebugGod,                // 命が減らない（調整用）
    Count
};

class Input {
public:
    // ウィンドウのメッセージから呼ぶ（vk = Windowsの仮想キーコード）
    void OnKeyDown(int vk);
    void OnKeyUp(int vk);
    void Clear();            // ウィンドウが非アクティブになったとき

    bool Down(Key k) const;      // 押されている
    bool Pressed(Key k) const;   // 押された瞬間
    void EndUpdate();            // ゲームの更新1回ごとに呼ぶ（「押された瞬間」をリセット）

private:
    bool m_down[256] = {};
    bool m_pressed[256] = {};
};
