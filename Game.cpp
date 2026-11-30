// =====================================================================
//  Game.cpp ― ゲームの進行とルール（描画は GameDraw.cpp）
// =====================================================================
#include "Game.h"
#include "Input.h"
#include <algorithm>
#include <cstdarg>
#include <cwchar>

using namespace gameconst;

std::wstring WFormat(const wchar_t* fmt, ...) {
    wchar_t buf[256];
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vswprintf(buf, 256, fmt, ap);
    va_end(ap);
    return n < 0 ? std::wstring() : std::wstring(buf);
}

// =====================================================================
//  初期化・進行
// =====================================================================
Game::Game(unsigned seed)
    : m_rng(seed), m_karma(static_cast<size_t>(KARMA_COLS * KARMA_ROWS)) {
    GoTitle();
}

float Game::Rand(float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(m_rng);
}

int Game::AppearFrames() const {
    return static_cast<int>(cfg::GHOST_APPEAR_TIME / cfg::FIXED_DT + 0.5f);
}

void Game::SetScene(Scene s) {
    m_scene = s;
    m_sceneTime = 0.0f;
}

void Game::GoTitle() {
    m_paused = false;
    m_records.clear();
    m_ghosts.clear();
    m_bullets.clear();
    m_souls.clear();
    m_particles.clear();
    m_texts.clear();
    for (KarmaBlock& k : m_karma) k = KarmaBlock{};
    m_damageFlash = m_healFlash = m_shake = 0.0f;
    SetScene(Scene::Title);
}

// 最初から（第一の生から）
void Game::StartRun() {
    m_life = cfg::LIFE_MAX;
    m_records.clear();
    m_stats = RunStats{};
    m_cleared = false;
    m_paused = false;
    m_particles.clear();
    m_texts.clear();
    m_damageFlash = m_healFlash = m_shake = 0.0f;
    BeginLife(0);
}

// 第 index 番目の生を始める。命はそのまま引き継ぐ
void Game::BeginLife(int index) {
    m_lifeIndex = index;
    m_frame = 0;

    m_records.resize(static_cast<size_t>(index + 1));
    m_records[index] = LifeRecord{};
    m_records[index].pos.reserve(LIFE_FRAMES);
    m_records[index].facing.reserve(LIFE_FRAMES);

    m_player = Player{};
    m_player.pos = cfg::PLAYER_SPAWN;
    m_player.invincible = cfg::SPAWN_INVINCIBLE_TIME;

    m_bullets.clear();
    m_souls.clear();
    for (KarmaBlock& k : m_karma) k = KarmaBlock{};

    // これまでの生が、すべて前世（ゴースト）として蘇る
    m_ghosts.clear();
    for (int i = 0; i < index; ++i) {
        Ghost g;
        g.life = i;
        g.hp = cfg::GHOST_HP;
        g.pos = m_records[i].pos.empty() ? cfg::PLAYER_SPAWN : m_records[i].pos[0];
        m_ghosts.push_back(g);
    }

    for (int i = 0; i < cfg::SOUL_START; ++i) SpawnSoul();
    m_soulTimer = cfg::SOUL_SPAWN_INTERVAL;
    SetScene(Scene::LifeIntro);
}

void Game::Die() {
    m_stats.lifeReached = m_lifeIndex;
    m_stats.timeInLife = static_cast<float>(m_frame) * cfg::FIXED_DT;
    Burst(m_player.pos, cfg::COL_PLAYER, 46, 280.0f, 4.0f, 1, 1.1f);
    Burst(m_player.pos, cfg::COL_DAMAGE, 20, 200.0f, 3.0f, 2, 0.7f);
    m_shake = 14.0f;
    SetScene(Scene::Dead);
}

// 三度の生を生き抜いた → 解脱
void Game::Liberate() {
    m_cleared = true;
    m_stats.lifeReached = m_lifeIndex;
    m_stats.timeInLife = cfg::LIFE_DURATION;
    for (Ghost& g : m_ghosts) {
        if (!g.alive) continue;
        Burst(g.pos, GhostColor(g.life), 34, 220.0f, 4.0f, 0, 1.3f);
        g.alive = false;
    }
    for (size_t i = 0; i < m_karma.size(); ++i) {
        KarmaBlock& k = m_karma[i];
        if (!k.alive) continue;
        Particle p;
        p.pos = KarmaRect(static_cast<int>(i)).Center();
        p.vel = Vec2(Rand(-30.0f, 30.0f), Rand(-120.0f, -40.0f));
        p.life = Rand(0.8f, 1.6f);
        p.size = Rand(4.0f, 7.0f);
        p.col = GhostColor(k.owner);
        p.kind = 1;
        p.spin = Rand(-4.0f, 4.0f);
        if (m_particles.size() < 4000) m_particles.push_back(p);
        k.alive = false;
    }
    for (Soul& s : m_souls) {
        if (s.alive) Burst(s.pos, cfg::COL_SOUL, 16, 140.0f, 3.0f, 0, 1.0f);
        s.alive = false;
    }
    m_bullets.clear();
    SetScene(Scene::Liberation);
}

// =====================================================================
//  更新（1/60秒ごと）
// =====================================================================
void Game::Update(const Input& in) {
    const float dt = cfg::FIXED_DT;
    m_time += dt;

    if (in.Pressed(Key::DebugHit)) m_showHit = !m_showHit;
    if (in.Pressed(Key::DebugGod)) m_godMode = !m_godMode;

    // ---- ポーズ中は時間を止める ----
    if (m_scene == Scene::Playing && m_paused) {
        if (in.Pressed(Key::Pause))      m_paused = false;
        else if (in.Pressed(Key::Retry)) StartRun();
        else if (in.Pressed(Key::Title)) GoTitle();
        return;
    }

    m_sceneTime += dt;
    switch (m_scene) {
    case Scene::Title:
        if (in.Pressed(Key::Confirm))    StartRun();
        else if (in.Pressed(Key::Pause)) m_quit = true;
        break;

    case Scene::LifeIntro:
        if (m_sceneTime >= cfg::INTRO_TIME || (m_sceneTime > 0.5f && in.Pressed(Key::Confirm))) {
            SetScene(Scene::Playing);
        }
        break;

    case Scene::Playing:
        if (in.Pressed(Key::Pause)) { m_paused = true; return; }
        UpdatePlaying(in, dt);
        break;

    case Scene::Reincarnate:
        if (m_sceneTime >= cfg::REINCARNATE_TIME) BeginLife(m_lifeIndex + 1);
        break;

    case Scene::Liberation:
        if (m_sceneTime >= cfg::LIBERATION_TIME) SetScene(Scene::Result);
        break;

    case Scene::Dead:
        if (m_sceneTime >= cfg::DEAD_TIME) SetScene(Scene::Result);
        break;

    case Scene::Result:
        if (m_sceneTime > 0.8f) {   // 撃ちっぱなしで即リトライしないよう少し待つ
            if (in.Pressed(Key::Confirm) || in.Pressed(Key::Retry))   StartRun();
            else if (in.Pressed(Key::Pause) || in.Pressed(Key::Title)) GoTitle();
        }
        break;
    }
    UpdateEffects(dt);
}

void Game::UpdatePlaying(const Input& in, float dt) {
    UpdatePlayer(in, dt);    // 動かす → 撃つ → 記録
    UpdateGhosts(dt);        // 前世を再生 → 前世の弾 → 業の障壁
    UpdateBullets(dt);
    UpdateSouls(dt);
    UpdateKarma(dt);

    // 命は刻々と減り続ける
    if (!m_godMode) m_life -= cfg::LIFE_DRAIN * dt;
    if (m_life <= 0.0f) {
        m_life = 0.0f;
        Die();
        return;
    }

    ++m_frame;
    if (m_frame >= LIFE_FRAMES) {
        if (m_lifeIndex + 1 < cfg::LIFE_COUNT) {
            m_bullets.clear();
            SetScene(Scene::Reincarnate);
        } else {
            Liberate();
        }
    }
}

// ---------------------------------------------------------------
//  プレイヤー
// ---------------------------------------------------------------
void Game::UpdatePlayer(const Input& in, float dt) {
    Player& p = m_player;

    Vec2 dir;
    if (in.Down(Key::Left))  dir.x -= 1.0f;
    if (in.Down(Key::Right)) dir.x += 1.0f;
    if (in.Down(Key::Up))    dir.y -= 1.0f;
    if (in.Down(Key::Down))  dir.y += 1.0f;
    p.moving = LengthSq(dir) > 0.0f;
    p.locked = in.Down(Key::Lock);
    if (p.moving) {
        dir = Normalize(dir);
        p.moveDir = dir;
        if (!p.locked) p.facing = dir;   // 向き固定中は向きを変えない
    }
    MoveCircle(p.pos, (dir * cfg::PLAYER_SPEED + p.knock) * dt, cfg::PLAYER_BODY_R);
    p.knock *= std::exp(-10.0f * dt);
    if (p.invincible > 0.0f) p.invincible -= dt;

    // ---- 3連射＋自動リロード ----
    if (p.burstLeft > 0) {
        p.burstTimer -= dt;
        if (p.burstTimer <= 0.0f) {
            FirePlayerBullet();
            --p.burstLeft;
            p.burstTimer += cfg::BURST_INTERVAL;
            if (p.burstLeft == 0) p.reloadTimer = cfg::RELOAD_TIME;
        }
    } else if (p.reloadTimer > 0.0f) {
        p.reloadTimer -= dt;
    } else if (in.Down(Key::Shoot)) {
        p.burstLeft = cfg::BURST_COUNT;
        FirePlayerBullet();                          // 1発目は押した瞬間に
        --p.burstLeft;
        p.burstTimer = cfg::BURST_INTERVAL;
        if (p.burstLeft == 0) p.reloadTimer = cfg::RELOAD_TIME;
    }

    // ---- この生の記録（次の生でゴーストが再生する） ----
    LifeRecord& rec = m_records[m_lifeIndex];
    rec.pos.push_back(p.pos);
    rec.facing.push_back(p.facing);
}

void Game::FirePlayerBullet() {
    Bullet b;
    b.pos = m_player.pos + m_player.facing * 16.0f;
    b.vel = m_player.facing * cfg::BULLET_SPEED;
    b.owner = -1;
    m_bullets.push_back(b);
    m_records[m_lifeIndex].shots.push_back({ m_frame, m_player.facing });
    Burst(b.pos, cfg::COL_PLAYER_BULLET, 3, 90.0f, 2.0f, 2, 0.15f);
}

// ---------------------------------------------------------------
//  ゴースト（前世の自分）
// ---------------------------------------------------------------
void Game::UpdateGhosts(float dt) {
    const int appear = AppearFrames();
    const int delay = static_cast<int>(cfg::KARMA_DELAY / cfg::FIXED_DT + 0.5f);
    const bool appeared = m_frame >= appear;

    for (Ghost& g : m_ghosts) {
        if (!g.alive) continue;
        const LifeRecord& rec = m_records[g.life];
        if (rec.pos.empty()) continue;

        // 記録をそのまま再生
        const int f = std::min(m_frame, static_cast<int>(rec.pos.size()) - 1);
        g.pos = rec.pos[f];
        g.facing = rec.facing[f];
        if (g.hitFlash > 0.0f) g.hitFlash -= dt;

        // 前世の射撃 → 自分を狙う弾になる（実体化前の射撃は出ない）
        while (g.nextShot < rec.shots.size() && rec.shots[g.nextShot].frame <= m_frame) {
            const ShotEvent& s = rec.shots[g.nextShot++];
            if (!appeared) continue;
            Bullet b;
            b.pos = g.pos + s.dir * 16.0f;
            b.vel = s.dir * cfg::GHOST_BULLET_SPEED;
            b.owner = g.life;
            m_bullets.push_back(b);
        }

        // 少し遅れて、通った跡が「業の障壁」になる
        const int d = m_frame - delay;
        if (d >= appear && d < static_cast<int>(rec.pos.size())) PlaceKarma(g, rec.pos[d]);

        // 過去の自分に触れてはいけない
        if (appeared && m_player.invincible <= 0.0f) {
            const Vec2 diff = m_player.pos - g.pos;
            if (Length(diff) < cfg::GHOST_BODY_R + cfg::PLAYER_BODY_R - 2.0f) {
                Damage(cfg::GHOST_TOUCH_DAMAGE, LengthSq(diff) > 0.01f ? Normalize(diff) : Vec2(-1.0f, 0.0f), true);
            }
        }
    }
}

void Game::HitGhost(Ghost& g, Vec2 hitDir) {
    --g.hp;
    g.hitFlash = 0.1f;
    Burst(g.pos - hitDir * 8.0f, Color(1, 1, 1, 1), 5, 150.0f, 2.0f, 2, 0.2f);
    if (g.hp > 0) return;

    // 前世を断った
    g.alive = false;
    ++m_stats.ghosts;
    const Color c = GhostColor(g.life);
    Burst(g.pos, c, 40, 280.0f, 4.0f, 0, 0.9f);
    Burst(g.pos, Color(1, 1, 1, 1), 12, 140.0f, 3.0f, 2, 0.5f);
    AddText(g.pos + Vec2(0.0f, -34.0f), L"前世を断った", c, 22.0f);
    m_shake = std::max(m_shake, 6.0f);
    if (cfg::GHOST_KILL_HEAL > 0.0f) m_life = std::min(cfg::LIFE_MAX, m_life + cfg::GHOST_KILL_HEAL);
}

// ---------------------------------------------------------------
//  業の障壁
// ---------------------------------------------------------------
int Game::KarmaCellIndex(Vec2 p) const {
    const int cx = static_cast<int>(std::floor((p.x - cfg::ARENA.x) / cfg::KARMA_CELL));
    const int cy = static_cast<int>(std::floor((p.y - cfg::ARENA.y) / cfg::KARMA_CELL));
    if (cx < 0 || cy < 0 || cx >= KARMA_COLS || cy >= KARMA_ROWS) return -1;
    return cy * KARMA_COLS + cx;
}

RectF Game::KarmaRect(int index) const {
    const int cx = index % KARMA_COLS, cy = index / KARMA_COLS;
    return { cfg::ARENA.x + static_cast<float>(cx) * cfg::KARMA_CELL, cfg::ARENA.y + static_cast<float>(cy) * cfg::KARMA_CELL,
             cfg::KARMA_CELL, cfg::KARMA_CELL };
}

void Game::PlaceKarma(Ghost& g, Vec2 pos) {
    const int idx = KarmaCellIndex(pos);
    if (idx < 0 || idx == g.lastKarmaCell) return;   // 同じマスに居続けても再生成しない
    g.lastKarmaCell = idx;
    KarmaBlock& k = m_karma[idx];
    if (k.alive) return;
    k.alive = true;
    k.owner = g.life;
    k.hp = cfg::KARMA_HP;
    k.age = 0.0f;
    // プレイヤーと重なって生まれたら、離れるまではすり抜けられる（閉じ込め防止）
    k.solid = !CircleRectOverlap(m_player.pos, cfg::PLAYER_BODY_R, KarmaRect(idx));
}

void Game::UpdateKarma(float dt) {
    for (size_t i = 0; i < m_karma.size(); ++i) {
        KarmaBlock& k = m_karma[i];
        if (!k.alive) continue;
        k.age += dt;
        if (!k.solid && !CircleRectOverlap(m_player.pos, cfg::PLAYER_BODY_R, KarmaRect(static_cast<int>(i)))) {
            k.solid = true;
        }
    }
}

// ---------------------------------------------------------------
//  移動と当たり判定
// ---------------------------------------------------------------
bool Game::HitsObstacle(Vec2 p, float r) const {
    for (const RectF& o : cfg::OBSTACLES) if (CircleRectOverlap(p, r, o)) return true;
    return false;
}

void Game::MoveCircle(Vec2& pos, Vec2 delta, float r) {
    // 速く動いても壁をすり抜けないよう、細かく分けて動かす
    int steps = static_cast<int>(std::ceil(Length(delta) / (r * 0.5f)));
    steps = std::max(1, std::min(steps, 16));
    const Vec2 step = delta / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        pos += step;
        ResolveCollisions(pos, r);
    }
}

void Game::ResolveCollisions(Vec2& pos, float r) {
    for (int iter = 0; iter < 2; ++iter) {
        for (const RectF& o : cfg::OBSTACLES) {
            Vec2 push;
            if (CircleRectPush(pos, r, o, &push)) pos += push;
        }
        const int idx = KarmaCellIndex(pos);
        if (idx >= 0) {
            const int cx = idx % KARMA_COLS, cy = idx / KARMA_COLS;
            for (int y = cy - 1; y <= cy + 1; ++y) {
                for (int x = cx - 1; x <= cx + 1; ++x) {
                    if (x < 0 || y < 0 || x >= KARMA_COLS || y >= KARMA_ROWS) continue;
                    const int j = y * KARMA_COLS + x;
                    const KarmaBlock& k = m_karma[j];
                    if (!k.alive || !k.solid) continue;
                    RectF rc = KarmaRect(j);
                    rc.x += 1.0f; rc.y += 1.0f; rc.w -= 2.0f; rc.h -= 2.0f;
                    Vec2 push;
                    if (CircleRectPush(pos, r, rc, &push)) pos += push;
                }
            }
        }
        pos.x = Clamp(pos.x, cfg::ARENA.x + r, cfg::ARENA.Right() - r);
        pos.y = Clamp(pos.y, cfg::ARENA.y + r, cfg::ARENA.Bottom() - r);
    }
}

// ---------------------------------------------------------------
//  弾
// ---------------------------------------------------------------
void Game::UpdateBullets(float dt) {
    const bool appeared = m_frame >= AppearFrames();

    for (Bullet& b : m_bullets) {
        if (!b.alive) continue;
        b.pos += b.vel * dt;
        const bool mine = b.owner < 0;

        if (!cfg::ARENA.Contains(b.pos)) { b.alive = false; continue; }
        if (HitsObstacle(b.pos, (mine ? cfg::BULLET_R : cfg::GHOST_BULLET_R) * 0.5f)) {
            b.alive = false;
            Burst(b.pos, mine ? cfg::COL_PLAYER_BULLET : GhostColor(b.owner), 4, 90.0f, 2.0f, 2, 0.2f);
            continue;
        }

        if (mine) {
            // 業の障壁を壊す
            const int idx = KarmaCellIndex(b.pos);
            if (idx >= 0 && m_karma[idx].alive) {
                KarmaBlock& k = m_karma[idx];
                b.alive = false;
                if (--k.hp <= 0) {
                    k.alive = false;
                    ++m_stats.blocks;
                    Burst(KarmaRect(idx).Center(), GhostColor(k.owner), 9, 170.0f, 4.0f, 1, 0.5f);
                }
                continue;
            }
            // 前世の自分を撃つ
            for (Ghost& g : m_ghosts) {
                if (!g.alive || !appeared) continue;
                if (Distance(b.pos, g.pos) < cfg::GHOST_BODY_R + cfg::BULLET_R) {
                    HitGhost(g, Normalize(b.vel));
                    b.alive = false;
                    break;
                }
            }
            if (!b.alive) continue;
            // 魂を浄化する
            for (Soul& s : m_souls) {
                if (!s.alive) continue;
                if (Distance(b.pos, s.pos) < cfg::SOUL_R + cfg::BULLET_R) {
                    PurifySoul(s);
                    b.alive = false;
                    break;
                }
            }
        } else {
            // 前世の弾が自分に当たる
            if (m_player.invincible <= 0.0f &&
                Distance(b.pos, m_player.pos) < cfg::PLAYER_HIT_R + cfg::GHOST_BULLET_R) {
                Damage(cfg::GHOST_BULLET_DAMAGE, Normalize(b.vel), false);
                b.alive = false;
            }
        }
    }
    m_bullets.erase(std::remove_if(m_bullets.begin(), m_bullets.end(),
                                   [](const Bullet& b) { return !b.alive; }), m_bullets.end());
}

void Game::Damage(float amount, Vec2 dir, bool touch) {
    if (m_player.invincible > 0.0f) return;
    m_player.invincible = cfg::INVINCIBLE_TIME;
    if (!m_godMode) m_life -= amount;
    m_stats.damage += amount;
    m_player.knock = dir * (touch ? 520.0f : 220.0f);
    m_shake = std::max(m_shake, touch ? 12.0f : 7.0f);
    m_damageFlash = 1.0f;
    Burst(m_player.pos, cfg::COL_DAMAGE, touch ? 26 : 14, 220.0f, 3.5f, 2, 0.5f);
    AddText(m_player.pos + Vec2(0.0f, -30.0f), WFormat(L"-%d", static_cast<int>(amount)), cfg::COL_DAMAGE, 22.0f);
    if (touch) AddText(m_player.pos + Vec2(0.0f, -54.0f), L"過去の自分に触れた", cfg::COL_DAMAGE, 16.0f);
}

// ---------------------------------------------------------------
//  魂
// ---------------------------------------------------------------
void Game::SpawnSoul() {
    const float margin = cfg::SOUL_R + 20.0f;
    for (int tries = 0; tries < 40; ++tries) {
        const Vec2 p(Rand(cfg::ARENA.x + margin, cfg::ARENA.Right() - margin),
                     Rand(cfg::ARENA.y + margin, cfg::ARENA.Bottom() - margin));
        if (Distance(p, m_player.pos) < cfg::SOUL_SAFE_DIST) continue;
        if (HitsObstacle(p, cfg::SOUL_R + 8.0f)) continue;
        bool crowded = false;
        for (const Soul& s : m_souls) if (s.alive && Distance(s.pos, p) < 70.0f) crowded = true;
        if (crowded) continue;
        Soul s;
        s.pos = p;
        s.heading = Rand(0.0f, 2.0f * kPI);
        s.phase = Rand(0.0f, 2.0f * kPI);
        m_souls.push_back(s);
        return;
    }
}

void Game::PurifySoul(Soul& s) {
    s.alive = false;
    ++m_stats.souls;
    m_life = std::min(cfg::LIFE_MAX, m_life + cfg::SOUL_HEAL);
    m_healFlash = 1.0f;
    Burst(s.pos, cfg::COL_SOUL, 22, 180.0f, 3.5f, 0, 0.8f);
    Burst(s.pos, Color(1, 1, 1, 1), 8, 90.0f, 2.5f, 2, 0.5f);
    AddText(s.pos + Vec2(0.0f, -30.0f), WFormat(L"+%d 浄化", static_cast<int>(cfg::SOUL_HEAL)), cfg::COL_SOUL, 20.0f);
}

void Game::UpdateSouls(float dt) {
    m_soulTimer -= dt;
    if (m_soulTimer <= 0.0f) {
        const int alive = static_cast<int>(std::count_if(m_souls.begin(), m_souls.end(),
                                                         [](const Soul& s) { return s.alive; }));
        if (alive < cfg::SOUL_MAX) SpawnSoul();
        m_soulTimer = cfg::SOUL_SPAWN_INTERVAL * Rand(0.75f, 1.25f);
    }

    const float r = cfg::SOUL_R;
    for (Soul& s : m_souls) {
        if (!s.alive) continue;
        s.age += dt;
        if (s.age >= cfg::SOUL_LIFETIME) {   // 放っておくと消える
            s.alive = false;
            Burst(s.pos, cfg::COL_SOUL.WithAlpha(0.6f), 8, 50.0f, 2.5f, 0, 0.6f);
            continue;
        }
        // ふわふわ漂う
        s.heading += std::sin(m_time * 0.9f + s.phase) * 1.4f * dt;
        Vec2 v = FromAngle(s.heading) * cfg::SOUL_SPEED;
        Vec2 next = s.pos + v * dt;
        if (next.x < cfg::ARENA.x + r || next.x > cfg::ARENA.Right() - r) { v.x = -v.x; s.heading = AngleOf(v); next = s.pos; }
        if (next.y < cfg::ARENA.y + r || next.y > cfg::ARENA.Bottom() - r) { v.y = -v.y; s.heading = AngleOf(v); next = s.pos; }
        if (HitsObstacle(next, r)) { s.heading += kPI; next = s.pos; }
        s.pos = next;
    }
    m_souls.erase(std::remove_if(m_souls.begin(), m_souls.end(),
                                 [](const Soul& s) { return !s.alive; }), m_souls.end());
}

// ---------------------------------------------------------------
//  演出
// ---------------------------------------------------------------
void Game::Burst(Vec2 pos, Color col, int count, float speed, float size, int kind, float life) {
    for (int i = 0; i < count && m_particles.size() < 4000; ++i) {
        Particle p;
        p.pos = pos;
        p.vel = FromAngle(Rand(0.0f, 2.0f * kPI)) * (speed * Rand(0.3f, 1.0f));
        p.life = life * Rand(0.6f, 1.0f);
        p.size = size * Rand(0.6f, 1.2f);
        p.col = col;
        p.kind = kind;
        p.rot = Rand(0.0f, 2.0f * kPI);
        p.spin = Rand(-8.0f, 8.0f);
        m_particles.push_back(p);
    }
}

void Game::AddText(Vec2 pos, const std::wstring& text, Color col, float size) {
    FloatText t;
    t.pos = pos;
    t.text = text;
    t.col = col;
    t.life = 0.9f;
    t.size = size;
    m_texts.push_back(t);
}

void Game::UpdateEffects(float dt) {
    for (Particle& p : m_particles) {
        p.age += dt;
        p.pos += p.vel * dt;
        p.vel *= std::exp(-3.0f * dt);
        p.rot += p.spin * dt;
    }
    m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(),
                                     [](const Particle& p) { return p.age >= p.life; }), m_particles.end());
    for (FloatText& t : m_texts) {
        t.age += dt;
        t.pos.y -= 28.0f * dt;
    }
    m_texts.erase(std::remove_if(m_texts.begin(), m_texts.end(),
                                 [](const FloatText& t) { return t.age >= t.life; }), m_texts.end());

    m_shake *= std::exp(-9.0f * dt);
    if (m_shake < 0.2f) m_shake = 0.0f;
    m_damageFlash = std::max(0.0f, m_damageFlash - dt * 2.2f);
    m_healFlash = std::max(0.0f, m_healFlash - dt * 3.0f);
}
