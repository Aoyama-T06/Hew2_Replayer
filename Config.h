#pragma once
// =====================================================================
//  Config.h ― 調整用パラメータ
//  ゲームバランス・ステージ・色・文言は、ほぼこのファイルだけで変えられます。
//  値を変えたら F5 で再ビルドするだけでOK。
// =====================================================================
#include "MathUtil.h"

namespace cfg {

// ---------------------------------------------------------------
//  画面
// ---------------------------------------------------------------
inline constexpr float SCREEN_W = 1280.0f;          // 論理解像度（ウィンドウに合わせて拡大縮小される）
inline constexpr float SCREEN_H = 720.0f;
inline constexpr float FIXED_DT = 1.0f / 60.0f;     // 1フレームの時間（60fps固定。記録と再生がズレないように）

// ---------------------------------------------------------------
//  輪廻（ラウンド）
// ---------------------------------------------------------------
inline constexpr int   LIFE_COUNT       = 3;        // 何回の生を生き抜けば「解脱」か
inline constexpr float LIFE_DURATION    = 30.0f;    // 1つの生の長さ（秒）
inline constexpr float INTRO_TIME       = 2.4f;     // 「第◯の生」表示の長さ（秒）※Spaceで飛ばせる
inline constexpr float REINCARNATE_TIME = 1.8f;     // 転生演出の長さ（秒）
inline constexpr float LIBERATION_TIME  = 3.2f;     // 解脱演出の長さ（秒）
inline constexpr float DEAD_TIME        = 1.8f;     // 敗北演出の長さ（秒）

// 各生の名前と説明（企画書の文言）。LIFE_COUNT を増やしたら行も足す
inline const wchar_t* const LIFE_TITLES[] = { L"魂を救う", L"業が返る", L"輪廻を越える" };
inline const wchar_t* const LIFE_DESCS[] = {
    L"命は時間と共に減り続ける。尽きる前に魂を撃って回復。",
    L"転生すると、前世の移動と射撃が敵になる。",
    L"二つの前世を乗り越え、最後まで生存。",
};

// ---------------------------------------------------------------
//  命
// ---------------------------------------------------------------
inline constexpr float LIFE_MAX              = 100.0f;
inline constexpr float LIFE_DRAIN            = 2.8f;   // 1秒ごとに減る命（30秒で84減る）
inline constexpr float SOUL_HEAL             = 15.0f;  // 魂を浄化したときの回復量
inline constexpr float GHOST_BULLET_DAMAGE   = 12.0f;  // ゴーストの弾に当たったとき
inline constexpr float GHOST_TOUCH_DAMAGE    = 25.0f;  // ゴーストの体に触れたとき（過去の自分に会ってはいけない）
inline constexpr float GHOST_KILL_HEAL       = 0.0f;   // ゴーストを倒したときの回復（企画書に記載なし→0）
inline constexpr float INVINCIBLE_TIME       = 1.0f;   // 被弾後の無敵時間（秒）
inline constexpr float SPAWN_INVINCIBLE_TIME = 1.5f;   // 生の開始直後の無敵時間（秒）

// ---------------------------------------------------------------
//  プレイヤー
// ---------------------------------------------------------------
inline constexpr Vec2  PLAYER_SPAWN  = { 130.0f, 388.0f }; // 毎回この位置から生まれる
inline constexpr float PLAYER_SPEED  = 260.0f;            // 移動速度（ピクセル/秒）
inline constexpr float PLAYER_BODY_R = 10.0f;             // 壁・ゴーストとの当たり判定の半径
inline constexpr float PLAYER_HIT_R  = 6.0f;              // 弾との当たり判定の半径（小さめ＝避けやすい）

// ---------------------------------------------------------------
//  射撃（3連射＋自動リロード）
// ---------------------------------------------------------------
inline constexpr int   BURST_COUNT    = 3;       // 1回で撃つ弾数
inline constexpr float BURST_INTERVAL = 0.07f;   // 連射の間隔（秒）
inline constexpr float RELOAD_TIME    = 0.5f;    // 自動リロードの時間（秒）＝この間がゴーストの弾の「すき間」になる
inline constexpr float BULLET_SPEED   = 720.0f;  // 自分の弾の速さ
inline constexpr float BULLET_R       = 5.0f;

// ---------------------------------------------------------------
//  ゴースト（前世の自分）
// ---------------------------------------------------------------
inline constexpr int   GHOST_HP           = 6;       // 何発で倒せるか
inline constexpr float GHOST_BODY_R       = 12.0f;
inline constexpr float GHOST_APPEAR_TIME  = 1.5f;    // 生の開始から実体化するまで（この間は無害）
inline constexpr float GHOST_BULLET_SPEED = 330.0f;  // ゴーストの弾の速さ（自分の弾より遅くして避けられるように）
inline constexpr float GHOST_BULLET_R     = 6.0f;

// ---------------------------------------------------------------
//  業の障壁（前世の軌跡が壁になる）
// ---------------------------------------------------------------
inline constexpr float KARMA_CELL  = 26.0f;   // 壁ブロック1個の大きさ（プレイヤーの直径より大きく＝1個壊せば通れる）
inline constexpr float KARMA_DELAY = 0.35f;   // ゴーストが通ってから壁になるまで（秒）
inline constexpr int   KARMA_HP    = 1;       // 何発で壊れるか

// ---------------------------------------------------------------
//  魂（撃つと浄化されて命が回復）
// ---------------------------------------------------------------
inline constexpr int   SOUL_START          = 2;       // 生の開始時にいる数
inline constexpr int   SOUL_MAX            = 5;       // 同時に出る最大数
inline constexpr float SOUL_SPAWN_INTERVAL = 2.2f;    // 湧く間隔（秒）
inline constexpr float SOUL_R              = 15.0f;
inline constexpr float SOUL_SPEED          = 45.0f;   // ふわふわ漂う速さ
inline constexpr float SOUL_LIFETIME       = 12.0f;   // 放っておくと消えるまで（秒）
inline constexpr float SOUL_SAFE_DIST      = 170.0f;  // プレイヤーのすぐ近くには湧かない

// ---------------------------------------------------------------
//  ステージ（戦う場所と障害物）
//  ARENA は KARMA_CELL で割り切れるサイズにしておく（1222 = 26×47, 624 = 26×24）
// ---------------------------------------------------------------
inline constexpr RectF ARENA = { 29.0f, 76.0f, 1222.0f, 624.0f };

// 障害物（x, y, 幅, 高さ）。弾も体も通れない
inline constexpr RectF OBSTACLES[] = {
    { 320.0f, 190.0f, 56.0f, 56.0f },
    { 320.0f, 530.0f, 56.0f, 56.0f },
    { 612.0f, 360.0f, 56.0f, 56.0f },
    { 904.0f, 190.0f, 56.0f, 56.0f },
    { 904.0f, 530.0f, 56.0f, 56.0f },
};

// ---------------------------------------------------------------
//  色
// ---------------------------------------------------------------
inline constexpr Color COL_BG            = Hex(0x10131c);
inline constexpr Color COL_GRID          = Hex(0x181d2a);
inline constexpr Color COL_ARENA_EDGE    = Hex(0x2a3245);
inline constexpr Color COL_HUD_BG        = Hex(0x0b0e15);
inline constexpr Color COL_TEXT          = Hex(0xeef2f8);
inline constexpr Color COL_TEXT_DIM      = Hex(0x8b95a8);
inline constexpr Color COL_PLAYER        = Hex(0x5fd4c4);  // 今の自分（ティール）
inline constexpr Color COL_PLAYER_BULLET = Hex(0xb4fff4);
inline constexpr Color COL_SOUL          = Hex(0xff6fb1);  // 魂（ピンク）
inline constexpr Color COL_DAMAGE        = Hex(0xff4d5e);
inline constexpr Color COL_GOLD          = Hex(0xffd98a);  // 解脱
inline constexpr Color COL_OBSTACLE      = Hex(0x262d3d);
inline constexpr Color COL_OBSTACLE_TOP  = Hex(0x39425a);
inline constexpr Color COL_OBSTACLE_EDGE = Hex(0x4c5873);

// 前世ごとの色：[0]=第一の生のゴースト（黄）, [1]=第二の生のゴースト（紫）, 以降は予備
inline constexpr Color GHOST_COLORS[] = { Hex(0xf6c945), Hex(0x9d6bff), Hex(0xff8a5b), Hex(0x5aa9ff) };

} // namespace cfg
