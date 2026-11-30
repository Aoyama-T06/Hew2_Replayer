#pragma once
// =====================================================================
//  Game.h ― リプレイ・エネミー（仮）本体
//
//  ■ ゲームの流れ
//    タイトル → 第一の生 → 転生 → 第二の生 → 転生 → 第三の生 → 解脱（クリア）
//    命が0になったら、その時点で敗北
//
//  ■ 仕組みのポイント
//    ・プレイ中は毎フレーム「位置・向き・撃った瞬間」を LifeRecord に記録する
//    ・次の生では、その記録をそのまま再生する Ghost（前世の自分）が現れる
//      → 前世の射撃が自分を狙う弾になり、通った道が「業の障壁」になる
//    ・60fps固定で更新しているので、記録と再生は1フレームもズレない
// =====================================================================
#include <vector>
#include <string>
#include <random>
#include "MathUtil.h"
#include "Config.h"

class Renderer;
class Input;

// Config から計算される定数
namespace gameconst {
inline constexpr int LIFE_FRAMES = static_cast<int>(cfg::LIFE_DURATION / cfg::FIXED_DT + 0.5f);  // 1つの生のフレーム数
inline constexpr int KARMA_COLS  = static_cast<int>(cfg::ARENA.w / cfg::KARMA_CELL + 0.5f);       // 障壁マスの横の数
inline constexpr int KARMA_ROWS  = static_cast<int>(cfg::ARENA.h / cfg::KARMA_CELL + 0.5f);       // 障壁マスの縦の数
inline constexpr int GHOST_COLOR_COUNT = static_cast<int>(sizeof(cfg::GHOST_COLORS) / sizeof(cfg::GHOST_COLORS[0]));
}

// 第 life 番目の生（0始まり）が前世になったときの色
inline Color GhostColor(int life) { return cfg::GHOST_COLORS[life % gameconst::GHOST_COLOR_COUNT]; }

// printf 形式で wstring を作る（%d, %.1f など数値用）
std::wstring WFormat(const wchar_t* fmt, ...);

// 画面の状態
enum class Scene {
    Title,        // タイトル
    LifeIntro,    // 「第◯の生」表示
    Playing,      // プレイ中
    Reincarnate,  // 転生演出
    Liberation,   // 解脱演出（クリア）
    Dead,         // 敗北演出
    Result,       // 結果
};

//=====================撃った瞬間を記憶するクラス＝＝＝＝＝＝＝＝＝＝＝＝

// ---- 前世の記録 ----
struct ShotEvent { int frame; Vec2 dir; };   // 何フレーム目に、どっちへ撃ったか
struct LifeRecord {
    std::vector<Vec2> pos;          // フレームごとの位置
    std::vector<Vec2> facing;       // フレームごとの向き
    std::vector<ShotEvent> shots;   // 撃った瞬間
};
//＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝＝

struct Player {
    Vec2  pos;
    Vec2  facing { 1.0f, 0.0f };    // 向いている方向（ここに撃つ）
    Vec2  moveDir { 1.0f, 0.0f };
    Vec2  knock;                    // ノックバック
    bool  moving = false;
    bool  locked = false;           // 向き固定キーを押しているか
    float invincible = 0.0f;        // 残り無敵時間
    int   burstLeft = 0;            // 連射の残り弾数
    float burstTimer = 0.0f;
    float reloadTimer = 0.0f;       // >0 の間はリロード中
};

struct Bullet {
    Vec2 pos, vel;
    int  owner = -1;                // -1 = 自分の弾, 0以上 = 何番目の前世の弾か
    bool alive = true;
};

struct Ghost {
    int   life = 0;                 // 何番目の生の記録を再生しているか
    Vec2  pos, facing { 1.0f, 0.0f };
    int   hp = 0;
    bool  alive = true;
    size_t nextShot = 0;            // 次に再生する射撃
    int   lastKarmaCell = -1;       // 最後に壁を置いたマス
    float hitFlash = 0.0f;
};

struct Soul {
    Vec2  pos;
    float heading = 0.0f;           // 漂う向き
    float age = 0.0f;
    float phase = 0.0f;             // 揺れ方の個体差
    bool  alive = true;
};

struct KarmaBlock {                 // 業の障壁 1マス
    bool  alive = false;
    bool  solid = false;            // 出現時にプレイヤーと重なっていたら、離れるまですり抜けられる
    int   owner = 0;                // どの前世の壁か（色）
    int   hp = 0;
    float age = 0.0f;
};

struct Particle {
    Vec2  pos, vel;
    float age = 0.0f, life = 1.0f, size = 3.0f, rot = 0.0f, spin = 0.0f;
    Color col;
    int   kind = 0;                 // 0=光の粒, 1=破片, 2=火花
};

struct FloatText {
    Vec2  pos;
    std::wstring text;
    Color col;
    float age = 0.0f, life = 1.0f, size = 20.0f;
};

struct RunStats {
    int   souls = 0;                // 浄化した魂
    int   ghosts = 0;               // 倒した前世
    int   blocks = 0;               // 壊した障壁
    float damage = 0.0f;            // 受けたダメージ
    int   lifeReached = 0;          // 何番目の生まで行ったか
    float timeInLife = 0.0f;        // その生で何秒生きたか
};

class Game {
public:
    explicit Game(unsigned seed = std::random_device{}());

    void Update(const Input& in);   // 1/60秒ごとに呼ぶ
    void Draw(Renderer& r);         // 毎フレーム呼ぶ
    bool WantsQuit() const { return m_quit; }

private:
    // ---- 進行 ----
    void SetScene(Scene s);
    void GoTitle();
    void StartRun();
    void BeginLife(int index);
    void Die();
    void Liberate();

    // ---- プレイ中の更新 ----
    void UpdatePlaying(const Input& in, float dt);
    void UpdatePlayer(const Input& in, float dt);
    void FirePlayerBullet();
    void UpdateGhosts(float dt);
    void UpdateBullets(float dt);
    void UpdateSouls(float dt);
    void UpdateKarma(float dt);
    void UpdateEffects(float dt);

    // ---- 小物 ----
    void SpawnSoul();
    void PurifySoul(Soul& s);
    void HitGhost(Ghost& g, Vec2 hitDir);
    void Damage(float amount, Vec2 dir, bool touch);
    void PlaceKarma(Ghost& g, Vec2 pos);
    void MoveCircle(Vec2& pos, Vec2 delta, float r);
    void ResolveCollisions(Vec2& pos, float r);
    bool HitsObstacle(Vec2 p, float r) const;
    int  KarmaCellIndex(Vec2 p) const;
    RectF KarmaRect(int index) const;
    float Rand(float lo, float hi);
    int  AppearFrames() const;

    // ---- 演出 ----
    void Burst(Vec2 pos, Color col, int count, float speed, float size, int kind, float life = 0.6f);
    void AddText(Vec2 pos, const std::wstring& text, Color col, float size = 20.0f);

    // ---- 描画（GameDraw.cpp） ----
    void DrawTitle(Renderer& r);
    void DrawWorld(Renderer& r);
    void DrawHUD(Renderer& r);
    void DrawOverlays(Renderer& r);
    void DrawResult(Renderer& r);
    void DrawRecordPath(Renderer& r, int life, Color col, float reveal, int step) const;

    std::mt19937 m_rng;
    Scene m_scene = Scene::Title;
    float m_sceneTime = 0.0f;   // 今のシーンの経過時間
    float m_time = 0.0f;        // 起動からの時間（演出用）
    bool  m_paused = false;
    bool  m_quit = false;
    bool  m_showHit = false;    // F1
    bool  m_godMode = false;    // F2
    bool  m_cleared = false;

    int   m_lifeIndex = 0;      // 今が何番目の生か（0始まり）
    int   m_frame = 0;          // 今の生の経過フレーム
    float m_life = cfg::LIFE_MAX;

    Player m_player;
    std::vector<LifeRecord> m_records;   // [生の番号] の記録
    std::vector<Ghost>      m_ghosts;
    std::vector<Bullet>     m_bullets;
    std::vector<Soul>       m_souls;
    float m_soulTimer = 0.0f;
    std::vector<KarmaBlock> m_karma;     // マス目（KARMA_COLS × KARMA_ROWS）

    std::vector<Particle>  m_particles;
    std::vector<FloatText> m_texts;
    float m_shake = 0.0f;
    float m_damageFlash = 0.0f;
    float m_healFlash = 0.0f;
    RunStats m_stats;

    friend struct GameInspector;   // 自動テスト用
};
