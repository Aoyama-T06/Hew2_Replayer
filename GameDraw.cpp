// =====================================================================
//  GameDraw.cpp ― 描画（見た目はすべてここ）
//  図形を先にまとめて描いてから文字を描くと、描画が速くなる
// =====================================================================
#include "Game.h"
#include "Renderer.h"
#include <algorithm>

using namespace gameconst;

namespace {

const Color kWhite(1.0f, 1.0f, 1.0f, 1.0f);
const wchar_t* const kKanji[] = { L"一", L"二", L"三", L"四", L"五", L"六", L"七", L"八", L"九" };

std::wstring Kanji(int n) { return (n >= 1 && n <= 9) ? kKanji[n - 1] : WFormat(L"%d", n); }
std::wstring LifeName(int i) { return L"第" + Kanji(i + 1) + L"の生"; }

const wchar_t* LifeTitle(int i) {
    const int n = static_cast<int>(sizeof(cfg::LIFE_TITLES) / sizeof(cfg::LIFE_TITLES[0]));
    return (i >= 0 && i < n) ? cfg::LIFE_TITLES[i] : L"";
}
const wchar_t* LifeDesc(int i) {
    const int n = static_cast<int>(sizeof(cfg::LIFE_DESCS) / sizeof(cfg::LIFE_DESCS[0]));
    return (i >= 0 && i < n) ? cfg::LIFE_DESCS[i] : L"";
}
std::wstring LifeHeading(int i) {
    const std::wstring t = LifeTitle(i);
    return t.empty() ? LifeName(i) : LifeName(i) + L" ｜ " + t;
}

// 影つき文字
void ShadowText(Renderer& r, const std::wstring& s, Vec2 pos, float size, Color col,
                TextAlign align = TextAlign::Left, bool bold = true) {
    r.Text(s, pos + Vec2(2.0f, 2.0f), size, Color(0.0f, 0.0f, 0.0f, 0.55f * col.a), align, bold);
    r.Text(s, pos, size, col, align, bold);
}

// 三角形の機体（自分・前世の自分）
void DrawShip(Renderer& r, Vec2 p, Vec2 dir, Color fill, float alpha, float scale = 1.0f) {
    const Vec2 n = Perp(dir);
    const Vec2 tip = p + dir * (17.0f * scale);
    const Vec2 bl = p - dir * (11.0f * scale) + n * (12.0f * scale);
    const Vec2 br = p - dir * (11.0f * scale) - n * (12.0f * scale);
    const Vec2 c = (tip + bl + br) / 3.0f;
    const Color edge = Mix(fill, kWhite, 0.45f).WithAlpha(alpha);
    r.Triangle(tip, bl, br, fill.WithAlpha(alpha));
    r.Triangle(Lerp(c, tip, 0.5f), Lerp(c, bl, 0.5f), Lerp(c, br, 0.5f), fill.Scaled(0.72f).WithAlpha(alpha));
    r.Line(tip, bl, 2.0f * scale, edge);
    r.Line(bl, br, 2.0f * scale, edge);
    r.Line(br, tip, 2.0f * scale, edge);
}

// 魂（ピンクの人魂）
void DrawSoul(Renderer& r, Vec2 p, float t, float alpha, float scale = 1.0f) {
    const Color pink = cfg::COL_SOUL.WithAlpha(alpha);
    const float s = scale;
    r.Glow(p, 36.0f * s, cfg::COL_SOUL.WithAlpha(0.32f * alpha));
    const float sway = std::sin(t * 5.0f) * 4.0f * s;
    r.Triangle(p + Vec2(-11.0f * s, -3.0f * s), p + Vec2(11.0f * s, -3.0f * s), p + Vec2(sway, -27.0f * s), pink);
    r.Triangle(p + Vec2(-13.0f * s, 3.0f * s), p + Vec2(-4.0f * s, -7.0f * s), p + Vec2(-16.0f * s + sway * 0.5f, -17.0f * s), pink);
    r.Triangle(p + Vec2(13.0f * s, 3.0f * s), p + Vec2(4.0f * s, -7.0f * s), p + Vec2(16.0f * s + sway * 0.5f, -17.0f * s), pink);
    r.Circle(p, 13.0f * s, pink);
    r.Circle(p + Vec2(-3.5f * s, -4.0f * s), 5.5f * s, Mix(cfg::COL_SOUL, kWhite, 0.5f).WithAlpha(0.6f * alpha));
    const Color eye = Hex(0x4a1030, alpha);
    r.Ellipse(p + Vec2(-4.5f * s, 2.0f * s), 1.8f * s, 2.8f * s, 0.0f, eye);
    r.Ellipse(p + Vec2(4.5f * s, 2.0f * s), 1.8f * s, 2.8f * s, 0.0f, eye);
}

// 蓮（解脱）
void DrawLotus(Renderer& r, Vec2 c, float size, Color col, float alpha) {
    const float angles[] = { -90.0f, -125.0f, -55.0f, -160.0f, -20.0f };
    for (int i = 4; i >= 0; --i) {
        const float a = angles[i] * kPI / 180.0f;
        const Vec2 d = FromAngle(a);
        const Color pc = Mix(col, kWhite, i == 0 ? 0.35f : 0.1f).WithAlpha(alpha * (i == 0 ? 1.0f : 0.85f));
        r.Ellipse(c + d * (size * 0.5f), size * 0.55f, size * 0.2f, a, pc);
    }
    r.Ellipse(c + Vec2(0.0f, size * 0.08f), size * 0.62f, size * 0.12f, 0.0f, col.Scaled(0.8f).WithAlpha(alpha));
}

void DrawArenaBase(Renderer& r) {
    const RectF& A = cfg::ARENA;
    for (float x = A.x; x <= A.Right() + 0.5f; x += cfg::KARMA_CELL * 2.0f) r.Rect(x, A.y, 1.0f, A.h, cfg::COL_GRID);
    for (float y = A.y; y <= A.Bottom() + 0.5f; y += cfg::KARMA_CELL * 2.0f) r.Rect(A.x, y, A.w, 1.0f, cfg::COL_GRID);
    r.RectOutline(A.x - 2.0f, A.y - 2.0f, A.w + 4.0f, A.h + 4.0f, 2.0f, cfg::COL_ARENA_EDGE);
    for (const RectF& o : cfg::OBSTACLES) {
        r.Rect(o.x + 4.0f, o.y + 6.0f, o.w, o.h, Color(0.0f, 0.0f, 0.0f, 0.35f));   // 影
        r.Rect(o.x, o.y, o.w, o.h, cfg::COL_OBSTACLE);
        r.Rect(o.x, o.y, o.w, o.h * 0.32f, cfg::COL_OBSTACLE_TOP);
        r.RectOutline(o.x, o.y, o.w, o.h, 2.0f, cfg::COL_OBSTACLE_EDGE);
    }
}

// 画面の縁を色で染める（被弾・命が少ない）
void Vignette(Renderer& r, Color c, float a, float w = 110.0f) {
    if (a <= 0.001f) return;
    const float W = cfg::SCREEN_W, H = cfg::SCREEN_H;
    const Color o = c.WithAlpha(a), z = c.WithAlpha(0.0f);
    r.TriangleGrad({ 0, 0 }, { w, 0 }, { w, H }, o, z, z);
    r.TriangleGrad({ 0, 0 }, { w, H }, { 0, H }, o, z, o);
    r.TriangleGrad({ W, 0 }, { W - w, 0 }, { W - w, H }, o, z, z);
    r.TriangleGrad({ W, 0 }, { W - w, H }, { W, H }, o, z, o);
    r.TriangleGrad({ 0, 0 }, { W, 0 }, { W, w }, o, o, z);
    r.TriangleGrad({ 0, 0 }, { W, w }, { 0, w }, o, z, z);
    r.TriangleGrad({ 0, H }, { W, H }, { W, H - w }, o, o, z);
    r.TriangleGrad({ 0, H }, { W, H - w }, { 0, H - w }, o, z, z);
}

} // namespace

// =====================================================================
//  入口
// =====================================================================
void Game::Draw(Renderer& r) {
    r.BeginFrame(cfg::COL_BG);
    r.SetOffset({});
    if (m_scene == Scene::Title) {
        DrawTitle(r);
    } else if (m_scene == Scene::Result) {
        DrawResult(r);
    } else {
        const Vec2 shake = m_shake > 0.0f ? Vec2(std::sin(m_time * 97.0f), std::cos(m_time * 83.0f)) * m_shake : Vec2{};
        r.SetOffset(shake);
        DrawWorld(r);
        r.SetOffset({});
        DrawHUD(r);
        DrawOverlays(r);
    }
    r.EndFrame();
}

// 第 life の生の軌跡を点線で描く（reveal: 0〜1 でどこまで描くか）
void Game::DrawRecordPath(Renderer& r, int life, Color col, float reveal, int step) const {
    if (life < 0 || life >= static_cast<int>(m_records.size())) return;
    const LifeRecord& rec = m_records[life];
    const int n = static_cast<int>(rec.pos.size());
    const int upto = static_cast<int>(static_cast<float>(n) * Clamp01(reveal));
    for (int i = step; i < upto; i += step) {
        if ((i / step) % 2 == 0) r.Line(rec.pos[i - step], rec.pos[i], 3.0f, col);
    }
    for (const ShotEvent& s : rec.shots) {
        if (s.frame >= upto) break;
        r.Circle(rec.pos[s.frame] + s.dir * 18.0f, 2.5f, col);
    }
    if (upto > 0) {
        r.Glow(rec.pos[upto - 1], 22.0f, col.WithAlpha(0.6f * col.a));
        r.Circle(rec.pos[upto - 1], 5.0f, col);
    }
}

// =====================================================================
//  フィールド
// =====================================================================
void Game::DrawWorld(Renderer& r) {
    const int appear = AppearFrames();
    const bool appeared = (m_scene != Scene::LifeIntro) && m_frame >= appear;

    DrawArenaBase(r);

    // ---- 業の障壁 ----
    for (size_t i = 0; i < m_karma.size(); ++i) {
        const KarmaBlock& k = m_karma[i];
        if (!k.alive) continue;
        const RectF rc = KarmaRect(static_cast<int>(i));
        const float pop = 0.35f + 0.65f * EaseOutCubic(k.age / 0.18f);
        const float s = (cfg::KARMA_CELL - 3.0f) * pop;
        const Vec2 c = rc.Center();
        const Color base = GhostColor(k.owner);
        const float a = k.solid ? 1.0f : 0.35f;
        const float x0 = c.x - s * 0.5f, y0 = c.y - s * 0.5f;
        r.Rect(x0, y0, s, s, Mix(base, cfg::COL_BG, 0.6f).WithAlpha(a));
        r.Rect(x0, y0, s, s * 0.3f, Mix(base, cfg::COL_BG, 0.3f).WithAlpha(a));
        r.RectOutline(x0, y0, s, s, 1.5f, base.WithAlpha(0.75f * a));
    }

    // ---- 魂 ----
    for (const Soul& s : m_souls) {
        float alpha = Clamp01(s.age / 0.5f);
        if (s.age > cfg::SOUL_LIFETIME - 2.0f && std::fmod(s.age * 8.0f, 1.0f) < 0.5f) alpha *= 0.35f;   // 消えそう
        DrawSoul(r, s.pos + Vec2(0.0f, std::sin(m_time * 3.0f + s.phase) * 3.0f), m_time + s.phase, alpha);
    }

    // ---- ゴースト（前世の自分） ----
    for (const Ghost& g : m_ghosts) {
        if (!g.alive) continue;
        const Color c = GhostColor(g.life);
        const LifeRecord& rec = m_records[g.life];
        if (appeared && !rec.pos.empty()) {   // 残像
            const int f = std::min(m_frame, static_cast<int>(rec.pos.size()) - 1);
            for (int k = 1; k <= 5; ++k) {
                const int ff = f - k * 4;
                if (ff < 0) break;
                DrawShip(r, rec.pos[ff], rec.facing[ff], c, 0.16f * (1.0f - k / 6.0f), 0.85f);
            }
        }
        if (appeared) {
            r.Glow(g.pos, 34.0f, c.WithAlpha(0.28f));
            DrawShip(r, g.pos, g.facing, g.hitFlash > 0.0f ? kWhite : c, 0.92f);
        } else {
            // まだ実体化していない（無害）
            DrawShip(r, g.pos, g.facing, c, 0.25f + 0.12f * std::sin(m_time * 25.0f));
            for (int j = 0; j < 8; ++j) r.Ring(g.pos, 22.0f, 1.5f, c.WithAlpha(0.6f), m_time * 2.0f + j * kPI / 4.0f, kPI / 8.0f);
        }
        if (g.hp < cfg::GHOST_HP) {
            r.Rect(g.pos.x - 15.0f, g.pos.y - 28.0f, 30.0f, 4.0f, Color(0.0f, 0.0f, 0.0f, 0.6f));
            r.Rect(g.pos.x - 15.0f, g.pos.y - 28.0f, 30.0f * g.hp / cfg::GHOST_HP, 4.0f, c);
        }
    }

    // ---- 弾（前世の弾 → 自分の弾） ----
    for (const Bullet& b : m_bullets) {
        if (b.owner < 0) continue;
        const Color c = GhostColor(b.owner);
        const float ang = AngleOf(b.vel);
        r.Glow(b.pos, 20.0f, c.WithAlpha(0.4f));
        r.Ellipse(b.pos, 11.0f, 7.5f, ang, c.Scaled(0.4f));
        r.Ellipse(b.pos, 9.5f, 6.0f, ang, c);
        r.Ellipse(b.pos, 4.5f, 2.8f, ang, Color(1.0f, 1.0f, 1.0f, 0.95f));
    }
    for (const Bullet& b : m_bullets) {
        if (b.owner >= 0) continue;
        r.Glow(b.pos, 12.0f, cfg::COL_PLAYER_BULLET.WithAlpha(0.35f));
        r.RectRot(b.pos, 16.0f, 4.5f, AngleOf(b.vel), cfg::COL_PLAYER_BULLET);
    }

    // ---- 自分 ----
    const Player& p = m_player;
    if (m_scene != Scene::Dead) {
        const bool blink = m_scene == Scene::Playing && p.invincible > 0.0f && std::fmod(m_time, 0.16f) < 0.08f;
        if (p.moving && m_scene == Scene::Playing) {   // スピード線（企画書の「≡」）
            const Vec2 back = -p.moveDir, n = Perp(p.moveDir);
            for (int k = -1; k <= 1; ++k) {
                const Vec2 s = p.pos + back * 18.0f + n * (k * 7.0f);
                r.Line(s, s + back * (k == 0 ? 16.0f : 10.0f), 2.0f, cfg::COL_PLAYER.WithAlpha(0.45f));
            }
        }
        const Color aim = cfg::COL_PLAYER.WithAlpha(p.locked ? 0.7f : 0.22f);   // 照準の点
        for (int k = 0; k < 4; ++k) r.Circle(p.pos + p.facing * (30.0f + k * 12.0f), p.locked ? 2.4f : 1.8f, aim);
        const Color glowCol = m_scene == Scene::Liberation ? cfg::COL_GOLD : cfg::COL_PLAYER;
        r.Glow(p.pos, m_scene == Scene::Liberation ? 60.0f : 30.0f, glowCol.WithAlpha(0.3f));
        DrawShip(r, p.pos, p.facing, cfg::COL_PLAYER, blink ? 0.25f : 1.0f);

        // 残弾（3つの点）とリロード
        const int ready = p.burstLeft > 0 ? p.burstLeft : (p.reloadTimer > 0.0f ? 0 : cfg::BURST_COUNT);
        for (int k = 0; k < cfg::BURST_COUNT; ++k) {
            const Vec2 d = p.pos + Vec2((k - (cfg::BURST_COUNT - 1) * 0.5f) * 7.0f, 23.0f);
            r.Circle(d, 2.2f, k < ready ? cfg::COL_PLAYER_BULLET : cfg::COL_TEXT_DIM.WithAlpha(0.4f));
        }
        if (p.reloadTimer > 0.0f) {
            r.Ring(p.pos, 25.0f, 2.0f, cfg::COL_PLAYER_BULLET.WithAlpha(0.45f), -kPI * 0.5f,
                   2.0f * kPI * (1.0f - p.reloadTimer / cfg::RELOAD_TIME));
        }
    }

    // ---- パーティクル ----
    for (const Particle& pt : m_particles) {
        const float t = pt.age / pt.life;
        const float a = 1.0f - t;
        if (pt.kind == 0) {
            r.Glow(pt.pos, pt.size * 3.0f, pt.col.WithAlpha(0.45f * a * pt.col.a));
            r.Circle(pt.pos, pt.size * (1.0f - t * 0.5f), pt.col.WithAlpha(a * pt.col.a), 10);
        } else if (pt.kind == 1) {
            r.RectRot(pt.pos, pt.size, pt.size, pt.rot, pt.col.WithAlpha(a * pt.col.a));
        } else {
            const Vec2 d = Normalize(pt.vel);
            r.Line(pt.pos - d * (pt.size * 2.5f), pt.pos, std::max(1.0f, pt.size * 0.6f), pt.col.WithAlpha(a * pt.col.a));
        }
    }

    // ---- 当たり判定（F1） ----
    if (m_showHit) {
        const Color hc(1.0f, 1.0f, 1.0f, 0.8f);
        r.Ring(p.pos, cfg::PLAYER_BODY_R, 1.0f, hc);
        r.Ring(p.pos, cfg::PLAYER_HIT_R, 1.0f, cfg::COL_DAMAGE);
        for (const Ghost& g : m_ghosts) if (g.alive) r.Ring(g.pos, cfg::GHOST_BODY_R, 1.0f, hc);
        for (const Soul& s : m_souls) r.Ring(s.pos, cfg::SOUL_R, 1.0f, hc);
        for (const Bullet& b : m_bullets) r.Ring(b.pos, b.owner < 0 ? cfg::BULLET_R : cfg::GHOST_BULLET_R, 1.0f, hc);
    }

    // ---- 文字（最後にまとめて） ----
    if (!appeared || m_frame < appear + 60) {
        for (const Ghost& g : m_ghosts) {
            if (!g.alive) continue;
            r.Text(L"前世の自分", g.pos + Vec2(0.0f, -46.0f), 15.0f, GhostColor(g.life), TextAlign::Center);
        }
    }
    for (const FloatText& t : m_texts) {
        const float a = 1.0f - SmoothStep(0.6f, 1.0f, t.age / t.life);
        ShadowText(r, t.text, t.pos, t.size, t.col.WithAlpha(a), TextAlign::Center);
    }
}

// =====================================================================
//  HUD（上部の帯）
// =====================================================================
void Game::DrawHUD(Renderer& r) {
    r.Rect(0.0f, 0.0f, cfg::SCREEN_W, 64.0f, cfg::COL_HUD_BG);
    r.Rect(0.0f, 64.0f, cfg::SCREEN_W, 1.0f, cfg::COL_ARENA_EDGE);

    // ---- 命ゲージ ----
    const float bx = 70.0f, by = 21.0f, bw = 320.0f, bh = 22.0f;
    const float ratio = Clamp01(m_life / cfg::LIFE_MAX);
    const bool low = ratio < 0.25f;
    Color fillC = low ? cfg::COL_DAMAGE : cfg::COL_PLAYER;
    if (low && std::fmod(m_time, 0.5f) < 0.25f) fillC = Mix(fillC, kWhite, 0.35f);
    r.Rect(bx - 2.0f, by - 2.0f, bw + 4.0f, bh + 4.0f, Hex(0x2a3245));
    r.Rect(bx, by, bw, bh, Hex(0x151a26));
    r.Rect(bx, by, bw * ratio, bh, fillC);
    for (float x = bx + 4.0f; x + bh * 0.6f < bx + bw * ratio; x += 10.0f) {   // 斜線（企画書のゲージ風）
        r.Line({ x, by + bh }, { x + bh * 0.6f, by }, 2.0f, Color(0.0f, 0.0f, 0.0f, 0.18f));
    }
    for (int k = 1; k < 10; ++k) r.Rect(bx + bw * k / 10.0f, by, 1.0f, bh, Color(0.0f, 0.0f, 0.0f, 0.35f));
    if (m_healFlash > 0.0f)   r.RectOutline(bx - 4.0f, by - 4.0f, bw + 8.0f, bh + 8.0f, 2.0f, cfg::COL_SOUL.WithAlpha(m_healFlash));
    if (m_damageFlash > 0.0f) r.RectOutline(bx - 4.0f, by - 4.0f, bw + 8.0f, bh + 8.0f, 2.0f, cfg::COL_DAMAGE.WithAlpha(m_damageFlash));

    // ---- 今の生と残り時間 ----
    const float tx = 500.0f, tw = 280.0f, ty = 44.0f;
    float remain = cfg::LIFE_DURATION - static_cast<float>(m_frame) * cfg::FIXED_DT;
    if (m_scene == Scene::Reincarnate || m_scene == Scene::Liberation) remain = 0.0f;
    remain = Clamp(remain, 0.0f, cfg::LIFE_DURATION);
    const Color accent = m_lifeIndex == 0 ? cfg::COL_PLAYER : GhostColor(m_lifeIndex - 1);
    r.Rect(tx, ty, tw, 6.0f, Hex(0x1d2333));
    r.Rect(tx, ty, tw * remain / cfg::LIFE_DURATION, 6.0f, accent);
    for (int i = 0; i < cfg::LIFE_COUNT; ++i) {   // 生の数（過去の生は前世の色）
        const Vec2 c(tx - 18.0f - static_cast<float>(cfg::LIFE_COUNT - 1 - i) * 14.0f, ty + 3.0f);
        if (i < m_lifeIndex)       r.Circle(c, 5.0f, GhostColor(i));
        else if (i == m_lifeIndex) { r.Circle(c, 5.0f, cfg::COL_PLAYER); r.Ring(c, 8.0f, 1.5f, cfg::COL_PLAYER.WithAlpha(0.5f + 0.5f * std::sin(m_time * 6.0f))); }
        else                       r.Ring(c, 5.0f, 1.5f, cfg::COL_TEXT_DIM);
    }

    // ---- 文字 ----
    ShadowText(r, L"命", { 28.0f, 13.0f }, 28.0f, cfg::COL_TEXT);
    r.Text(WFormat(L"%d", static_cast<int>(std::ceil(m_life))), { bx + bw + 12.0f, 17.0f }, 22.0f, low ? cfg::COL_DAMAGE : cfg::COL_TEXT);
    r.Text(LifeHeading(m_lifeIndex), { 640.0f, 7.0f }, 22.0f, cfg::COL_TEXT, TextAlign::Center);
    r.Text(WFormat(L"%.1f", remain), { tx + tw + 12.0f, 34.0f }, 18.0f, cfg::COL_TEXT_DIM);
    r.Text(WFormat(L"浄化した魂  %d", m_stats.souls), { 1250.0f, 9.0f }, 18.0f, cfg::COL_SOUL, TextAlign::Right);
    r.Text(WFormat(L"断った前世  %d", m_stats.ghosts), { 1250.0f, 34.0f }, 18.0f, cfg::COL_TEXT_DIM, TextAlign::Right);
    if (m_godMode) r.Text(L"F2：命が減らない（調整用）", { 640.0f, 701.0f }, 13.0f, cfg::COL_DAMAGE, TextAlign::Center, false);
}

// =====================================================================
//  シーンごとの重ね表示
// =====================================================================
void Game::DrawOverlays(Renderer& r) {
    const float W = cfg::SCREEN_W, H = cfg::SCREEN_H;
    const float t = m_sceneTime;

    if (m_scene == Scene::Playing) {
        Vignette(r, cfg::COL_DAMAGE, 0.5f * m_damageFlash);
        if (m_life < cfg::LIFE_MAX * 0.25f) Vignette(r, cfg::COL_DAMAGE, 0.12f + 0.1f * std::sin(m_time * 6.0f), 70.0f);
    }

    switch (m_scene) {
    case Scene::LifeIntro: {
        const float in = EaseOutCubic(t / 0.35f);
        const float out = 1.0f - SmoothStep(cfg::INTRO_TIME - 0.35f, cfg::INTRO_TIME, t);
        const float a = in * out;
        const Color accent = m_lifeIndex == 0 ? cfg::COL_PLAYER : GhostColor(m_lifeIndex - 1);
        const float top = 150.0f;   // 生まれる位置（画面中央の左）を隠さない高さ
        r.Rect(0.0f, top, W, 150.0f, Color(0.03f, 0.04f, 0.07f, 0.82f * a));
        r.Rect(0.0f, top, W * in, 2.0f, accent.WithAlpha(a));
        r.Rect(W * (1.0f - in), top + 148.0f, W * in, 2.0f, accent.WithAlpha(a));
        const float slide = (1.0f - in) * 60.0f;
        ShadowText(r, LifeHeading(m_lifeIndex), { 640.0f - slide, top + 16.0f }, 54.0f, cfg::COL_TEXT.WithAlpha(a), TextAlign::Center);
        r.Text(LifeDesc(m_lifeIndex), { 640.0f + slide, top + 98.0f }, 22.0f, Mix(cfg::COL_TEXT, accent, 0.35f).WithAlpha(a), TextAlign::Center, false);
        if (m_lifeIndex == 0) {
            r.Text(L"移動：WASD / 矢印キー　　射撃：Space　　向き固定：Shift", { 640.0f, top + 166.0f }, 18.0f,
                   cfg::COL_TEXT_DIM.WithAlpha(a), TextAlign::Center, false);
        }
        if (m_lifeIndex > 0) r.Rect(0.0f, 0.0f, W, H, Color(0.92f, 0.95f, 1.0f, 1.0f - Clamp01(t / 0.5f)));   // 白から明ける
        break;
    }
    case Scene::Reincarnate: {
        const float T = cfg::REINCARNATE_TIME;
        r.Rect(0.0f, 0.0f, W, H, Color(0.02f, 0.02f, 0.05f, 0.6f * SmoothStep(0.0f, 0.3f, t)));
        // 終わった生の軌跡が、次の生で敵になる色で浮かび上がる
        DrawRecordPath(r, m_lifeIndex, GhostColor(m_lifeIndex).WithAlpha(0.85f), t / 1.0f, 5);
        const float ta = SmoothStep(0.15f, 0.45f, t);
        r.Rect(0.0f, 226.0f, W, 192.0f, Color(0.02f, 0.02f, 0.05f, 0.55f * ta));
        ShadowText(r, L"転生", { 640.0f, 236.0f }, 96.0f, cfg::COL_TEXT.WithAlpha(ta), TextAlign::Center);
        r.Text(LifeName(m_lifeIndex + 1) + L"へ ― この生が、次の敵になる。", { 640.0f, 366.0f }, 24.0f,
               GhostColor(m_lifeIndex).WithAlpha(ta), TextAlign::Center);
        r.Rect(0.0f, 0.0f, W, H, Color(0.92f, 0.95f, 1.0f, SmoothStep(T - 0.5f, T, t)));   // 白く飛ぶ
        break;
    }
    case Scene::Liberation: {
        const float T = cfg::LIBERATION_TIME;
        for (int k = 0; k < 4; ++k) {   // 金色の光が広がる
            const float rt = t - k * 0.25f;
            if (rt <= 0.0f) continue;
            const float u = Clamp01(rt / 1.6f);
            r.Ring(m_player.pos, EaseOutCubic(u) * 900.0f + 10.0f, 6.0f, cfg::COL_GOLD.WithAlpha(0.6f * (1.0f - u)));
        }
        r.Rect(0.0f, 0.0f, W, H, Color(1.0f, 0.96f, 0.88f, 0.55f * SmoothStep(0.2f, 1.2f, t)));
        const float la = SmoothStep(0.5f, 1.2f, t);
        DrawLotus(r, { 640.0f, 380.0f }, 170.0f, cfg::COL_GOLD, 0.45f * la);
        r.Text(L"解脱", { 640.0f, 250.0f }, 120.0f, Hex(0x8a5a12, la), TextAlign::Center);
        r.Text(L"輪廻を断った。", { 640.0f, 420.0f }, 28.0f, Hex(0x6b4a12, la), TextAlign::Center);
        r.Rect(0.0f, 0.0f, W, H, Color(1.0f, 0.98f, 0.94f, SmoothStep(T - 0.6f, T, t)));
        break;
    }
    case Scene::Dead: {
        const float T = cfg::DEAD_TIME;
        r.Rect(0.0f, 0.0f, W, H, Color(0.08f, 0.0f, 0.02f, 0.6f * SmoothStep(0.0f, 0.8f, t)));
        const float ta = SmoothStep(0.3f, 0.8f, t);
        ShadowText(r, L"命が尽きた", { 640.0f, 280.0f }, 72.0f, Hex(0xff8a95, ta), TextAlign::Center);
        r.Text(LifeName(m_lifeIndex) + WFormat(L"・%.1f秒", m_stats.timeInLife), { 640.0f, 392.0f }, 22.0f,
               cfg::COL_TEXT_DIM.WithAlpha(ta), TextAlign::Center, false);
        r.Rect(0.0f, 0.0f, W, H, Color(0.0f, 0.0f, 0.0f, SmoothStep(T - 0.4f, T, t)));
        break;
    }
    default:
        break;
    }

    if (m_scene == Scene::Playing && m_paused) {
        r.Rect(0.0f, 0.0f, W, H, Color(0.02f, 0.03f, 0.05f, 0.72f));
        ShadowText(r, L"ポーズ", { 640.0f, 236.0f }, 60.0f, cfg::COL_TEXT, TextAlign::Center);
        r.Text(L"Esc：再開　　R：最初から　　T：タイトルへ", { 640.0f, 346.0f }, 24.0f, cfg::COL_TEXT, TextAlign::Center, false);
        r.Text(L"F1：当たり判定の表示　　F2：命が減らない（調整用）", { 640.0f, 396.0f }, 18.0f, cfg::COL_TEXT_DIM, TextAlign::Center, false);
    }
}

// =====================================================================
//  タイトル
// =====================================================================
void Game::DrawTitle(Renderer& r) {
    const float W = cfg::SCREEN_W, H = cfg::SCREEN_H;
    for (float x = 0.0f; x <= W; x += 52.0f) r.Rect(x, 0.0f, 1.0f, H, cfg::COL_GRID);
    for (float y = 0.0f; y <= H; y += 52.0f) r.Rect(0.0f, y, W, 1.0f, cfg::COL_GRID);

    // 3つの生が巡り続けるデモ（今の自分・第一の前世・第二の前世）
    struct Orbit { Color c; float ax, ay, fx, fy, ph; };
    const Orbit orbits[3] = {
        { cfg::COL_PLAYER, 480.0f, 230.0f, 0.50f, 0.74f, 0.0f },
        { GhostColor(0),   520.0f, 250.0f, 0.58f, 0.46f, 2.1f },
        { GhostColor(1),   440.0f, 270.0f, 0.36f, 0.64f, 4.2f },
    };
    auto orbitPos = [](const Orbit& o, float tt) {
        return Vec2(640.0f + std::sin(tt * o.fx + o.ph) * o.ax, 380.0f + std::sin(tt * o.fy + o.ph * 1.3f) * o.ay);
    };
    for (const Orbit& o : orbits) {
        for (int k = 1; k < 34; k += 2) {
            const float tt = m_time - k * 0.06f;
            r.Line(orbitPos(o, tt), orbitPos(o, tt - 0.06f), 3.0f, o.c.WithAlpha(0.55f * (1.0f - k / 34.0f)));
        }
        const Vec2 p = orbitPos(o, m_time);
        r.Glow(p, 30.0f, o.c.WithAlpha(0.3f));
        DrawShip(r, p, Normalize(p - orbitPos(o, m_time - 0.02f)), o.c, 0.95f);
    }
    r.Rect(0.0f, 0.0f, W, H, Color(0.04f, 0.05f, 0.08f, 0.5f));

    // ---- 世界のルール（企画書「この世界のこと」） ----
    const float cw = 278.0f, ch = 110.0f, gap = 16.0f, cy = 360.0f;
    const float cx0 = (W - (cw * 4.0f + gap * 3.0f)) * 0.5f;
    const Color accents[4] = { cfg::COL_PLAYER, GhostColor(0), cfg::COL_SOUL, cfg::COL_GOLD };
    for (int i = 0; i < 4; ++i) {
        const float x = cx0 + i * (cw + gap);
        r.Rect(x, cy, cw, ch, Hex(0x141924, 0.92f));
        r.RectOutline(x, cy, cw, ch, 1.5f, Hex(0x2c3448));
        r.Rect(x, cy, cw, 3.0f, accents[i]);
        const Vec2 ic(x + 46.0f, cy + ch * 0.5f + 2.0f);
        switch (i) {
        case 0:   // 転生：巡る矢印
            r.Ring(ic, 19.0f, 4.0f, accents[0], -kPI * 0.95f, kPI * 0.8f);
            r.Ring(ic, 19.0f, 4.0f, accents[0], kPI * 0.05f, kPI * 0.8f);
            r.Triangle(ic + Vec2(19.0f * std::cos(-kPI * 0.15f), 19.0f * std::sin(-kPI * 0.15f)) + Vec2(-6.0f, -6.0f),
                       ic + Vec2(19.0f * std::cos(-kPI * 0.15f), 19.0f * std::sin(-kPI * 0.15f)) + Vec2(7.0f, -2.0f),
                       ic + Vec2(19.0f * std::cos(-kPI * 0.15f), 19.0f * std::sin(-kPI * 0.15f)) + Vec2(-1.0f, 7.0f), accents[0]);
            r.Triangle(ic - Vec2(19.0f * std::cos(-kPI * 0.15f), 19.0f * std::sin(-kPI * 0.15f)) - Vec2(-6.0f, -6.0f),
                       ic - Vec2(19.0f * std::cos(-kPI * 0.15f), 19.0f * std::sin(-kPI * 0.15f)) - Vec2(7.0f, -2.0f),
                       ic - Vec2(19.0f * std::cos(-kPI * 0.15f), 19.0f * std::sin(-kPI * 0.15f)) - Vec2(-1.0f, 7.0f), accents[0]);
            break;
        case 1:   // 業：前世の自分と、その軌跡の壁
            for (int k = 0; k < 3; ++k) {
                const float bx = ic.x - 30.0f + k * 13.0f, by = ic.y + 8.0f - k * 6.0f;
                r.Rect(bx, by, 11.0f, 11.0f, Mix(accents[1], cfg::COL_BG, 0.55f));
                r.RectOutline(bx, by, 11.0f, 11.0f, 1.0f, accents[1]);
            }
            DrawShip(r, ic + Vec2(12.0f, -8.0f), Normalize(Vec2(1.0f, -0.45f)), accents[1], 1.0f, 0.9f);
            break;
        case 2:   // 救済：魂
            DrawSoul(r, ic + Vec2(0.0f, 6.0f), m_time, 1.0f, 0.95f);
            break;
        default:  // 解脱：蓮
            DrawLotus(r, ic + Vec2(0.0f, 6.0f), 30.0f, accents[3], 1.0f);
            break;
        }
    }

    // ---- 文字 ----
    r.Text(L"PROTOTYPE", { 640.0f, 84.0f }, 16.0f, cfg::COL_TEXT_DIM, TextAlign::Center);
    ShadowText(r, L"リプレイ・エネミー", { 640.0f, 104.0f }, 88.0f, cfg::COL_TEXT, TextAlign::Center);
    ShadowText(r, L"前世の業を撃ち抜き、輪廻を断て。", { 640.0f, 228.0f }, 28.0f, cfg::COL_PLAYER, TextAlign::Center);

    const std::wstring words[4] = { L"転生", L"業", L"救済", L"解脱" };
    const std::wstring lines[4][2] = {
        { WFormat(L"%d秒ごとに", static_cast<int>(cfg::LIFE_DURATION)), L"新たな人生へ" },
        { L"自分の行動が", L"来世の脅威に" },
        { L"魂を解放して", L"命を回復" },
        { WFormat(L"%dつの生を", cfg::LIFE_COUNT), L"生き抜く" },
    };
    for (int i = 0; i < 4; ++i) {
        const float x = cx0 + i * (cw + gap);
        r.Text(words[i], { x + 92.0f, cy + 14.0f }, 26.0f, accents[i]);
        r.Text(lines[i][0], { x + 92.0f, cy + 54.0f }, 16.0f, cfg::COL_TEXT, TextAlign::Left, false);
        r.Text(lines[i][1], { x + 92.0f, cy + 77.0f }, 16.0f, cfg::COL_TEXT, TextAlign::Left, false);
    }

    const float blink = 0.55f + 0.45f * std::sin(m_time * 4.0f);
    ShadowText(r, L"Space で はじめる", { 640.0f, 522.0f }, 32.0f, cfg::COL_TEXT.WithAlpha(blink), TextAlign::Center);
    r.Text(L"移動：WASD / 矢印キー　　射撃：Space（押しっぱなしで3連射）　　向き固定：Shift",
           { 640.0f, 596.0f }, 18.0f, cfg::COL_TEXT_DIM, TextAlign::Center, false);
    r.Text(L"ポーズ：Esc　　全画面：F11", { 640.0f, 624.0f }, 18.0f, cfg::COL_TEXT_DIM, TextAlign::Center, false);
    r.Text(L"Esc：終了", { 1260.0f, 692.0f }, 14.0f, cfg::COL_TEXT_DIM, TextAlign::Right, false);
}

// =====================================================================
//  結果
// =====================================================================
void Game::DrawResult(Renderer& r) {
    const float W = cfg::SCREEN_W, H = cfg::SCREEN_H;
    const float t = m_sceneTime;

    // 背景：すべての生の軌跡（最後の生は自分の色、それ以外は前世の色）
    DrawArenaBase(r);
    const int lives = static_cast<int>(m_records.size());
    for (int i = 0; i < lives; ++i) {
        const Color c = (i == lives - 1) ? cfg::COL_PLAYER : GhostColor(i);
        DrawRecordPath(r, i, c.WithAlpha(0.55f), Clamp01(t / 1.2f), 4);
    }
    r.Rect(0.0f, 0.0f, W, H, Color(0.03f, 0.04f, 0.07f, 0.55f));

    const float px = 400.0f, py = 300.0f, pw = 480.0f, ph = 226.0f;
    r.Rect(px, py, pw, ph, Hex(0x0e121b, 0.88f));
    r.RectOutline(px, py, pw, ph, 1.5f, m_cleared ? cfg::COL_GOLD.WithAlpha(0.6f) : Hex(0x3a4258));

    // 凡例
    for (int i = 0; i < lives; ++i) {
        const Color c = (i == lives - 1) ? cfg::COL_PLAYER : GhostColor(i);
        r.Rect(40.0f + i * 130.0f, 668.0f, 14.0f, 14.0f, c);
    }

    // ---- 文字 ----
    if (m_cleared) {
        ShadowText(r, L"解脱", { 640.0f, 90.0f }, 110.0f, cfg::COL_GOLD, TextAlign::Center);
        r.Text(Kanji(cfg::LIFE_COUNT) + L"度の生を生き抜き、輪廻を断った。", { 640.0f, 234.0f }, 26.0f, cfg::COL_TEXT, TextAlign::Center);
    } else {
        ShadowText(r, L"命が尽きた", { 640.0f, 110.0f }, 76.0f, Hex(0xff8a95), TextAlign::Center);
        r.Text(LifeName(m_stats.lifeReached) + WFormat(L"・%.1f秒で輪廻に還った", m_stats.timeInLife),
               { 640.0f, 234.0f }, 26.0f, cfg::COL_TEXT, TextAlign::Center);
    }

    struct Row { std::wstring label, value; };
    const Row rows[5] = {
        { L"浄化した魂",     WFormat(L"%d", m_stats.souls) },
        { L"断った前世",     WFormat(L"%d", m_stats.ghosts) },
        { L"壊した業の障壁", WFormat(L"%d", m_stats.blocks) },
        { L"受けたダメージ", WFormat(L"%d", static_cast<int>(m_stats.damage)) },
        { m_cleared ? L"残った命" : L"たどり着いた生",
          m_cleared ? WFormat(L"%d", static_cast<int>(std::ceil(m_life))) : LifeName(m_stats.lifeReached) },
    };
    for (int i = 0; i < 5; ++i) {
        const float y = py + 18.0f + i * 40.0f;
        r.Text(rows[i].label, { px + 36.0f, y }, 22.0f, cfg::COL_TEXT_DIM, TextAlign::Left, false);
        r.Text(rows[i].value, { px + pw - 36.0f, y }, 24.0f, cfg::COL_TEXT, TextAlign::Right);
    }
    for (int i = 0; i < lives; ++i) {
        r.Text(LifeName(i), { 60.0f + i * 130.0f, 664.0f }, 16.0f, cfg::COL_TEXT_DIM, TextAlign::Left, false);
    }
    if (t > 0.8f) {
        const float blink = 0.6f + 0.4f * std::sin(m_time * 4.0f);
        r.Text(L"Space / R：もう一度　　Esc：タイトルへ", { 640.0f, 572.0f }, 22.0f, cfg::COL_TEXT.WithAlpha(blink), TextAlign::Center);
    }

    // 演出から明ける
    if (m_cleared) r.Rect(0.0f, 0.0f, W, H, Color(1.0f, 0.98f, 0.94f, 1.0f - Clamp01(t / 0.6f)));
    else           r.Rect(0.0f, 0.0f, W, H, Color(0.0f, 0.0f, 0.0f, 1.0f - Clamp01(t / 0.4f)));
}
