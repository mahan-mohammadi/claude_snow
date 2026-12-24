
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace {

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 760;
constexpr float CELL_W = 4.0f;
constexpr float GRAVITY = 980.0f;
constexpr float MAX_BALL_RADIUS = 30.0f;
constexpr float OVERLOAD_RADIUS = 38.0f;
constexpr float SHATTER_SPEED = 560.0f;
constexpr float PI_F = 3.14159265f;


enum class SnowLevel {
    Off = 0,
    Light = 1,
    Normal = 2,
    Heavy = 3,
    Blizzard = 4
};

struct Flake {
    float x;
    float y;
    float r;
    float speed;
    float phase;
    float depth;
};

struct Particle {
    float x;
    float y;
    float vx;
    float vy;
    float r;
    float life;
    float maxLife;
    Color color;
};

struct SnowSurface {
    float x;
    float width;
    float baseY;
    float maxHeight;
    std::vector<float> heights;

    void init(float startX, float w, float y, float maxH) {
        x = startX;
        width = w;
        baseY = y;
        maxHeight = maxH;
        int cols = static_cast<int>(std::ceil(width / CELL_W)) + 1;
        heights.assign(cols, 0.0f);
    }

    bool containsX(float px, float margin = 0.0f) const {
        return px >= x - margin && px <= x + width + margin;
    }

    int indexForX(float px) const {
        int idx = static_cast<int>((px - x) / CELL_W);
        return std::clamp(idx, 0, static_cast<int>(heights.size()) - 1);
    }

    float heightAt(float px) const {
        if (heights.empty() || px < x || px > x + width) {
            return 0.0f;
        }
        float fIdx = (px - x) / CELL_W;
        int i0 = std::clamp(static_cast<int>(fIdx), 0, static_cast<int>(heights.size()) - 1);
        int i1 = std::min(i0 + 1, static_cast<int>(heights.size()) - 1);
        float t = fIdx - static_cast<float>(i0);
        return heights[i0] * (1.0f - t) + heights[i1] * t;
    }

    float surfaceY(float px) const {
        return baseY - heightAt(px);
    }

    float slopeAt(float px) const {
        float dx = CELL_W * 1.5f;
        float yL = surfaceY(std::clamp(px - dx, x, x + width));
        float yR = surfaceY(std::clamp(px + dx, x, x + width));
        return (yR - yL) / (2.0f * dx);
    }

    void deposit(float px, float amount, float radius) {
        if (!containsX(px, radius)) {
            return;
        }
        int rCols = std::max(1, static_cast<int>(radius / CELL_W));
        int center = indexForX(px);
        int n = static_cast<int>(heights.size());
        for (int i = std::max(0, center - rCols); i <= std::min(n - 1, center + rCols); ++i) {
            float colX = x + static_cast<float>(i) * CELL_W;
            float dist = std::abs(colX - px);
            if (dist <= radius) {
                float w = std::cos((dist / radius) * (PI_F * 0.5f));
                heights[i] = std::clamp(heights[i] + amount * w, 0.0f, maxHeight);
            }
        }
    }

    float scoop(float px, float amount, float radius) {
        if (!containsX(px, radius)) {
            return 0.0f;
        }
        float removed = 0.0f;
        int rCols = std::max(1, static_cast<int>(radius / CELL_W));
        int center = indexForX(px);
        int n = static_cast<int>(heights.size());
        for (int i = std::max(0, center - rCols); i <= std::min(n - 1, center + rCols); ++i) {
            float colX = x + static_cast<float>(i) * CELL_W;
            float dist = std::abs(colX - px);
            if (dist <= radius) {
                float w = std::cos((dist / radius) * (PI_F * 0.5f));
                float cut = std::min(heights[i], amount * w);
                heights[i] -= cut;
                removed += cut;
            }
        }
        return removed;
    }

    void relax(int passes) {
        int n = static_cast<int>(heights.size());
        constexpr float maxDiff = 3.2f;
        for (int p = 0; p < passes; ++p) {
            for (int i = 0; i < n - 1; ++i) {
                float diff = heights[i] - heights[i + 1];
                if (std::abs(diff) > maxDiff) {
                    float transfer = (std::abs(diff) - maxDiff) * 0.35f;
                    if (diff > 0.0f) {
                        heights[i] -= transfer;
                        heights[i + 1] += transfer;
} else {
                        heights[i] += transfer;
                        heights[i + 1] -= transfer;
                    }
                }
            }
            if (n > 2) {
                heights[0] *= 0.92f;
                heights[n - 1] *= 0.92f;
            }
        }
    }

    void draw() const {
        int n = static_cast<int>(heights.size());
        if (n < 2) {
            return;
        }
        for (int i = 0; i < n - 1; ++i) {
            float h0 = heights[i];
            float h1 = heights[i + 1];
            if (h0 < 0.3f && h1 < 0.3f) {
                continue;
            }
            float x0 = x + static_cast<float>(i) * CELL_W;
            float x1 = x + static_cast<float>(i + 1) * CELL_W;
            Vector2 p0{x0, baseY - h0};
            Vector2 p1{x1, baseY - h1};
            Vector2 b0{x0, baseY + 1.0f};
            Vector2 b1{x1, baseY + 1.0f};
            DrawTriangle(p0, b0, b1, Color{236, 243, 250, 245});
            DrawTriangle(p0, b1, p1, Color{236, 243, 250, 245});
            DrawLineEx(p0, p1, 1.5f, Color{255, 255, 255, 255});
        }
    }
};

struct Snowball {
    int id;
    float x;
    float y;
    float vx;
    float vy;
    float r;
    bool grounded;
    bool grabbed;
    int snowmanId;
    int tier;
};

struct Snowman {
    int id;
    int ballIds[3];
    int count;
    bool topHat;
    Color scarfColor;
};

struct Sim {
    std::mt19937 rng{20261224};
    SnowLevel level = SnowLevel::Normal;
    bool reducedMotion = false;
    bool meltingEnabled = false;
    float idleTimer = 0.0f;
    float frostAlpha = 0.0f;
    float simTime = 0.0f;
    int nextBallId = 1;
    int nextSnowmanId = 1;

    Rectangle promptBox{};
    Rectangle snowToggleBtn{};

    SnowSurface ledge{};
    SnowSurface floor{};
    std::vector<Flake> flakes;
    std::vector<Particle> particles;
    std::vector<Snowball> balls;
    std::vector<Snowman> snowmen;

    int grabbedBallId = -1;
    int rollingBallId = -1;
    Vector2 prevMouse{};
    Vector2 mouseVel{};

    float randRange(float lo, float hi) {
        std::uniform_real_distribution<float> dist(lo, hi);
        return dist(rng);
    }

    int targetFlakeCount() const {
        int base = 0;
        switch (level) {
            case SnowLevel::Off: base = 0; break;
            case SnowLevel::Light: base = 55; break;
            case SnowLevel::Normal: base = 140; break;
            case SnowLevel::Heavy: base = 280; break;
            case SnowLevel::Blizzard: base = 480; break;
        }
        if (idleTimer > 8.0f && level != SnowLevel::Off) {
            base = static_cast<int>(base * 1.45f);
        }
        return base;
    }

    float windStrength() const {
        switch (level) {
            case SnowLevel::Off: return 0.0f;
            case SnowLevel::Light: return 12.0f;
            case SnowLevel::Normal: return 26.0f;
            case SnowLevel::Heavy: return 48.0f;
            case SnowLevel::Blizzard: return 115.0f;
        }
        return 20.0f;
    }

    const char* levelLabel() const {
        switch (level) {
            case SnowLevel::Off: return "Off";
            case SnowLevel::Light: return "Light";
            case SnowLevel::Normal: return "Normal";
            case SnowLevel::Heavy: return "Heavy";
            case SnowLevel::Blizzard: return "Blizzard";
        }
        return "Normal";
    }

    Flake spawnFlake(bool randomY) {
        Flake f{};
        f.depth = randRange(0.35f, 1.0f);
        f.x = randRange(-60.0f, static_cast<float>(SCREEN_W) + 60.0f);
        f.y = randomY ? randRange(0.0f, static_cast<float>(SCREEN_H)) : randRange(-40.0f, -4.0f);
        f.r = 1.2f + f.depth * 2.4f;
        f.speed = (32.0f + f.depth * 62.0f) * (level == SnowLevel::Blizzard ? 1.55f : 1.0f);
        f.phase = randRange(0.0f, 6.28f);
        return f;
    }
void init() {
        float boxW = 680.0f;
        float boxH = 128.0f;
        promptBox = {(SCREEN_W - boxW) * 0.5f, SCREEN_H * 0.54f, boxW, boxH};
        snowToggleBtn = {static_cast<float>(SCREEN_W) - 138.0f, 20.0f, 118.0f, 36.0f};

        ledge.init(promptBox.x + 14.0f, promptBox.width - 28.0f, promptBox.y + 1.0f, 62.0f);
        floor.init(0.0f, static_cast<float>(SCREEN_W), static_cast<float>(SCREEN_H) - 30.0f, 95.0f);

        seedInitialSnow();
        flakes.clear();
        int count = targetFlakeCount();
        for (int i = 0; i < count; ++i) {
            flakes.push_back(spawnFlake(true));
        }
        prevMouse = GetMousePosition();
    }

    void seedInitialSnow() {
        for (size_t i = 0; i < ledge.heights.size(); ++i) {
            float t = static_cast<float>(i) / static_cast<float>(ledge.heights.size() - 1);
            float edgeFade = std::sin(t * PI_F);
            ledge.heights[i] = (6.5f + 3.5f * std::sin(t * 14.0f)) * std::pow(edgeFade, 0.35f);
        }
        for (size_t i = 0; i < floor.heights.size(); ++i) {
            float t = static_cast<float>(i) / static_cast<float>(floor.heights.size() - 1);
            floor.heights[i] = 9.0f + 4.0f * std::sin(t * 10.0f);
        }
    }

    void resetAll() {
        balls.clear();
        snowmen.clear();
        particles.clear();
        grabbedBallId = -1;
        rollingBallId = -1;
        idleTimer = 0.0f;
        frostAlpha = 0.0f;
        ledge.heights.assign(ledge.heights.size(), 0.0f);
        floor.heights.assign(floor.heights.size(), 0.0f);
        seedInitialSnow();
    }

    Snowball* findBall(int id) {
        for (auto& b : balls) {
            if (b.id == id) {
                return &b;
            }
        }
        return nullptr;
    }

    Snowman* findSnowman(int id) {
        for (auto& sm : snowmen) {
            if (sm.id == id) {
                return &sm;
            }
        }
        return nullptr;
    }

    void spawnBurst(float x, float y, int count, float speedScale, Color col = Color{240, 246, 255, 255}) {
        for (int i = 0; i < count; ++i) {
            float ang = randRange(0.0f, 2.0f * PI_F);
            float spd = randRange(35.0f, 185.0f) * speedScale;
            Particle p{};
            p.x = x + randRange(-4.0f, 4.0f);
            p.y = y + randRange(-4.0f, 4.0f);
            p.vx = std::cos(ang) * spd;
            p.vy = std::sin(ang) * spd - 55.0f;
            p.r = randRange(1.5f, 4.2f);
            p.maxLife = randRange(0.35f, 0.95f);
            p.life = p.maxLife;
            p.color = col;
            particles.push_back(p);
        }
    }

    void detachFromSnowman(int ballId) {
        Snowball* b = findBall(ballId);
        if (!b || b->snowmanId == -1) {
            return;
        }
        int smId = b->snowmanId;
        Snowman* sm = findSnowman(smId);
        if (!sm) {
            b->snowmanId = -1;
            b->tier = 0;
            return;
        }
        int tierIdx = -1;
        for (int i = 0; i < sm->count; ++i) {
            if (sm->ballIds[i] == ballId) {
                tierIdx = i;
                break;
            }
        }
        if (tierIdx == -1) {
            b->snowmanId = -1;
            return;
        }
        for (int i = tierIdx; i < sm->count; ++i) {
            if (Snowball* upper = findBall(sm->ballIds[i])) {
                upper->snowmanId = -1;
                upper->tier = 0;
                upper->grounded = false;
            }
        }
        sm->count = tierIdx;
        if (sm->count < 2) {
            for (int i = 0; i < sm->count; ++i) {
                if (Snowball* rem = findBall(sm->ballIds[i])) {
                    rem->snowmanId = -1;
                    rem->tier = 0;
                }
            }
            snowmen.erase(
                std::remove_if(snowmen.begin(), snowmen.end(), [smId](const Snowman& s) { return s.id == smId; }),
                snowmen.end()
            );
        }
    }
void shatterBall(int ballId) {
        Snowball* b = findBall(ballId);
        if (!b) {
            return;
        }
        float bx = b->x;
        float by = b->y;
        float br = b->r;
        detachFromSnowman(ballId);
        if (grabbedBallId == ballId) grabbedBallId = -1;
        if (rollingBallId == ballId) rollingBallId = -1;

        spawnBurst(bx, by, static_cast<int>(14 + br * 0.9f), 1.25f);
        if (ledge.containsX(bx) && std::abs(by - ledge.surfaceY(bx)) < 80.0f) {
            ledge.deposit(bx, br * 0.45f, br * 1.4f);
        } else {
            floor.deposit(bx, br * 0.45f, br * 1.4f);
        }
        balls.erase(
            std::remove_if(balls.begin(), balls.end(), [ballId](const Snowball& sb) { return sb.id == ballId; }),
            balls.end()
        );
    }

    bool tryStackSnowball(Snowball& top) {
        if (top.snowmanId != -1) {
            return false;
        }
        float speed = std::hypot(top.vx, top.vy);
        if (speed > SHATTER_SPEED * 0.7f) {
            return false;
        }
        for (auto& base : balls) {
            if (base.id == top.id || base.grabbed) {
                continue;
            }
            if (top.y >= base.y) {
                continue;
            }
            float dx = std::abs(top.x - base.x);
            float dy = base.y - top.y;
            float sumR = top.r + base.r;
            if (dx < sumR * 0.65f && dy > sumR * 0.45f && dy < sumR * 1.25f && top.r <= base.r * 1.15f) {
                if (base.snowmanId == -1 && base.grounded) {
                    Snowman sm{};
                    sm.id = nextSnowmanId++;
                    sm.ballIds[0] = base.id;
                    sm.ballIds[1] = top.id;
                    sm.ballIds[2] = -1;
                    sm.count = 2;
                    sm.topHat = (rng() % 2 == 0);
                    Color palette[4] = {
                        {209, 68, 56, 255},
                        {56, 138, 102, 255},
                        {68, 122, 196, 255},
                        {214, 146, 52, 255}
                    };
                    sm.scarfColor = palette[rng() % 4];
                    base.snowmanId = sm.id;
                    base.tier = 0;
                    base.vx = 0.0f;
                    base.vy = 0.0f;
                    top.snowmanId = sm.id;
                    top.tier = 1;
                    top.x = base.x;
                    top.y = base.y - base.r - top.r * 0.78f;
                    top.vx = 0.0f;
                    top.vy = 0.0f;
                    top.grounded = true;
                    snowmen.push_back(sm);
                    spawnBurst(top.x, top.y + top.r * 0.5f, 10, 0.5f);
                    return true;
                }
                if (base.snowmanId != -1) {
                    Snowman* sm = findSnowman(base.snowmanId);
                    if (sm && sm->count == 2 && sm->ballIds[1] == base.id) {
                        sm->ballIds[2] = top.id;
                        sm->count = 3;
                        top.snowmanId = sm->id;
                        top.tier = 2;
                        top.x = base.x;
                        top.y = base.y - base.r - top.r * 0.78f;
                        top.vx = 0.0f;
                        top.vy = 0.0f;
                        top.grounded = true;
                        spawnBurst(top.x, top.y + top.r * 0.5f, 14, 0.6f);
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void resolveSurfaceCollision(Snowball& b, SnowSurface& surf, float dt, bool& shouldShatter) {
        if (!surf.containsX(b.x, b.r * 0.5f)) {
            return;
        }
        float clampedX = std::clamp(b.x, surf.x, surf.x + surf.width);
        float sy = surf.surfaceY(clampedX);
float bottom = b.y + b.r;
        bool passingDown = (b.vy >= -40.0f) && (bottom >= sy - 2.0f) && (b.y - b.r < surf.baseY + 18.0f);
        if (!passingDown) {
            return;
        }
        float impactSpeed = std::abs(b.vy);
        if (impactSpeed > SHATTER_SPEED) {
            shouldShatter = true;
            return;
        }
        b.y = sy - b.r;
        float slope = surf.slopeAt(clampedX);
        float slopeAccel = (GRAVITY * slope) / (1.0f + slope * slope);

        if (impactSpeed > 130.0f) {
            b.vy = -b.vy * 0.22f;
            b.vx += slope * impactSpeed * 0.25f;
            spawnBurst(b.x, sy, 6, 0.45f);
        } else {
            b.grounded = true;
            b.vx += slopeAccel * dt;
            b.vx *= std::pow(0.985f, dt * 60.0f);
            b.vy = b.vx * slope;
        }

        if (std::abs(b.vx) > 25.0f && surf.heightAt(clampedX) > 1.5f) {
            float scooped = surf.scoop(clampedX, std::abs(b.vx) * dt * 0.02f, b.r * 0.7f);
            b.r += scooped * 0.015f;
            if (b.r > OVERLOAD_RADIUS) {
                shouldShatter = true;
            }
        }
    }

    void handleInput(float dt) {
        Vector2 mouse = GetMousePosition();
        Vector2 delta{mouse.x - prevMouse.x, mouse.y - prevMouse.y};
        float mouseDist = std::hypot(delta.x, delta.y);
        if (dt > 0.0001f) {
            mouseVel.x = mouseVel.x * 0.55f + (delta.x / dt) * 0.45f;
            mouseVel.y = mouseVel.y * 0.55f + (delta.y / dt) * 0.45f;
        }

        if (mouseDist > 1.5f || IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            idleTimer = 0.0f;
            frostAlpha = std::max(0.0f, frostAlpha - dt * 1.4f);
        } else {
            idleTimer += dt;
            if (idleTimer > 10.0f && level != SnowLevel::Off && !reducedMotion) {
                frostAlpha = std::min(0.42f, frostAlpha + dt * 0.045f);
            }
        }

        if (IsKeyPressed(KEY_R)) resetAll();
        if (IsKeyPressed(KEY_M)) meltingEnabled = !meltingEnabled;
        if (IsKeyPressed(KEY_F)) reducedMotion = !reducedMotion;
        if (IsKeyPressed(KEY_SPACE)) {
            level = (level == SnowLevel::Off) ? SnowLevel::Normal : SnowLevel::Off;
        }
        if (IsKeyPressed(KEY_ONE)) level = SnowLevel::Off;
        if (IsKeyPressed(KEY_TWO)) level = SnowLevel::Light;
        if (IsKeyPressed(KEY_THREE)) level = SnowLevel::Normal;
        if (IsKeyPressed(KEY_FOUR)) level = SnowLevel::Heavy;
        if (IsKeyPressed(KEY_FIVE)) level = SnowLevel::Blizzard;

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (CheckCollisionPointRec(mouse, snowToggleBtn)) {
                int next = (static_cast<int>(level) + 1) % 5;
                level = static_cast<SnowLevel>(next);
                prevMouse = mouse;
                return;
            }

            int hitId = -1;
            for (int i = static_cast<int>(balls.size()) - 1; i >= 0; --i) {
                float d = std::hypot(mouse.x - balls[i].x, mouse.y - balls[i].y);
                if (d <= balls[i].r + 6.0f) {
                    hitId = balls[i].id;
                    break;
                }
            }

            if (hitId != -1) {
                detachFromSnowman(hitId);
                if (Snowball* b = findBall(hitId)) {
                    b->grabbed = true;
                    b->grounded = false;
                    grabbedBallId = hitId;
                }
            } else {
                SnowSurface* target = nullptr;
                if (ledge.containsX(mouse.x) && std::abs(mouse.y - ledge.surfaceY(mouse.x)) < 44.0f && ledge.heightAt(mouse.x) > 2.5f) {
                    target = &ledge;
                } else if (floor.containsX(mouse.x) && std::abs(mouse.y - floor.surfaceY(mouse.x)) < 48.0f && floor.heightAt(mouse.x) > 2.5f) {
                    target = &floor;
                }
                if (target) {
                    Snowball sb{};
                    sb.id = nextBallId++;
                    sb.r = 9.0f;
                    sb.x = mouse.x;
                    sb.y = target->surfaceY(mouse.x) - sb.r;
                    sb.vx = 0.0f;
                    sb.vy = 0.0f;
                    sb.grounded = true;
                    sb.grabbed = true;
                    sb.snowmanId = -1;
                    sb.tier = 0;
                    balls.push_back(sb);
                    rollingBallId = sb.id;
                    target->scoop(mouse.x, 3.0f, 14.0f);
                    spawnBurst(sb.x, sb.y, 5, 0.35f);
                }
            }
        }

        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            if (grabbedBallId != -1) {
                if (Snowball* b = findBall(grabbedBallId)) {
                    b->x = std::clamp(mouse.x, b->r, static_cast<float>(SCREEN_W) - b->r);
                    b->y = std::clamp(mouse.y, b->r, floor.baseY - b->r);
                    b->vx = mouseVel.x * 0.55f;
                    b->vy = mouseVel.y * 0.55f;
                }
            } else if (rollingBallId != -1) {
                if (Snowball* b = findBall(rollingBallId)) {
                    SnowSurface* surf = (std::abs(mouse.y - ledge.baseY) < std::abs(mouse.y - floor.baseY) && ledge.containsX(mouse.x, 20.0f))
                        ? &ledge
                        : &floor;
                    float clampedX = std::clamp(mouse.x, surf->x, surf->x + surf->width);
                    float moveDist = std::abs(clampedX - b->x);
                    b->x = clampedX;
                    b->y = surf->surfaceY(clampedX) - b->r * 0.88f;
                    if (moveDist > 0.5f) {
                        surf->scoop(clampedX, moveDist * 0.06f, b->r * 0.85f);
                        b->r += moveDist * 0.042f;
                        if (moveDist > 4.0f) {
                            spawnBurst(b->x, b->y + b->r * 0.7f, 1, 0.25f);
                        }
                    }
                    if (b->r > OVERLOAD_RADIUS) {
                        shatterBall(rollingBallId);
                    }
                }
            }
        }

        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (grabbedBallId != -1) {
                if (Snowball* b = findBall(grabbedBallId)) {
                    b->grabbed = false;
                    b->vx = std::clamp(mouseVel.x * 0.65f, -750.0f, 750.0f);
                    b->vy = std::clamp(mouseVel.y * 0.65f, -750.0f, 750.0f);
                    tryStackSnowball(*b);
                }
                grabbedBallId = -1;
            }
            if (rollingBallId != -1) {
                if (Snowball* b = findBall(rollingBallId)) {
                    b->grabbed = false;
                    b->r = std::min(b->r, MAX_BALL_RADIUS);
                    b->vx = std::clamp(mouseVel.x * 0.5f, -650.0f, 650.0f);
                    b->vy = std::clamp(mouseVel.y * 0.2f, -250.0f, 100.0f);
                }
                rollingBallId = -1;
            }
        }

        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            SnowSurface* target = (ledge.containsX(mouse.x, 12.0f) && std::abs(mouse.y - ledge.baseY) < 95.0f)
                ? &ledge
                : (std::abs(mouse.y - floor.baseY) < 140.0f ? &floor : nullptr);
            if (target) {
                target->deposit(mouse.x, 95.0f * dt, 34.0f);
                if (mouseDist > 2.0f) {
                    spawnBurst(mouse.x, target->surfaceY(std::clamp(mouse.x, target->x, target->x + target->width)), 1, 0.25f);
                }
            }
        } else if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && mouseDist > 2.0f) {
            auto brushSurface = [&](SnowSurface& surf) {
                if (surf.containsX(mouse.x, 22.0f)) {
                    float sy = surf.surfaceY(std::clamp(mouse.x, surf.x, surf.x + surf.width));
                    if (mouse.y >= sy - 18.0f && mouse.y <= surf.baseY + 12.0f) {
                        float cleared = surf.scoop(mouse.x, std::min(16.0f, mouseDist * 0.45f), 26.0f);
                        if (cleared > 0.6f) {
                            spawnBurst(mouse.x, sy, std::min(5, static_cast<int>(cleared * 0.4f) + 1), 0.45f);
                        }
                    }
                }
            };
            brushSurface(ledge);
            brushSurface(floor);
        }

        prevMouse = mouse;
    }

    void update(float dt) {
        simTime += dt;
        handleInput(dt);

        if (reducedMotion) {
            return;
        }

        int desired = targetFlakeCount();
        while (static_cast<int>(flakes.size()) < desired) {
            flakes.push_back(spawnFlake(false));
        }
        if (static_cast<int>(flakes.size()) > desired) {
            flakes.resize(desired);
        }

        float wind = windStrength();
        for (auto& f : flakes) {
            float sway = std::sin(simTime * 1.8f + f.phase) * 18.0f * f.depth;
            f.x += (wind * f.depth + sway) * dt;
            f.y += f.speed * dt;

            if (f.x < -70.0f) f.x = static_cast<float>(SCREEN_W) + 50.0f;
            if (f.x > static_cast<float>(SCREEN_W) + 70.0f) f.x = -50.0f;

            bool landed = false;
            if (ledge.containsX(f.x) && f.y >= ledge.surfaceY(f.x) && f.y <= ledge.baseY + 6.0f) {
                ledge.deposit(f.x, 0.55f * f.depth, 10.0f);
                landed = true;
            } else if (f.y >= floor.surfaceY(f.x)) {
                floor.deposit(f.x, 0.65f * f.depth, 12.0f);
                landed = true;
            }
            if (landed || f.y > static_cast<float>(SCREEN_H) + 10.0f) {
                f = spawnFlake(false);
            }
        }

        ledge.relax(1);
        floor.relax(1);

        std::vector<int> toShatter;
        for (auto& b : balls) {
            if (b.grabbed || b.snowmanId != -1) {
                continue;
            }
            b.grounded = false;
            b.vy += GRAVITY * dt;
            b.x += b.vx * dt;
            b.y += b.vy * dt;

            if (b.x - b.r < 0.0f) {
                b.x = b.r;
                if (std::abs(b.vx) > SHATTER_SPEED) {
                    toShatter.push_back(b.id);
                    continue;
                }
                b.vx = -b.vx * 0.45f;
            } else if (b.x + b.r > static_cast<float>(SCREEN_W)) {
                b.x = static_cast<float>(SCREEN_W) - b.r;
                if (std::abs(b.vx) > SHATTER_SPEED) {
                    toShatter.push_back(b.id);
                    continue;
                }
                b.vx = -b.vx * 0.45f;
            }

            bool broke = false;
            resolveSurfaceCollision(b, ledge, dt, broke);
            if (!broke) {
                resolveSurfaceCollision(b, floor, dt, broke);
            }
            if (broke) {
                toShatter.push_back(b.id);
                continue;
            }

            tryStackSnowball(b);
        }

        for (size_t i = 0; i < balls.size(); ++i) {
            for (size_t j = i + 1; j < balls.size(); ++j) {
                Snowball& a = balls[i];
                Snowball& b = balls[j];
                if (a.grabbed || b.grabbed) continue;
                if (a.snowmanId != -1 && a.snowmanId == b.snowmanId) continue;

                float dx = b.x - a.x;
                float dy = b.y - a.y;
                float dist = std::hypot(dx, dy);
                float minDist = a.r + b.r;
                if (dist > 0.001f && dist < minDist) {
                    float nx = dx / dist;
                    float ny = dy / dist;
                    float relVx = b.vx - a.vx;
                    float relVy = b.vy - a.vy;
                    float closing = relVx * nx + relVy * ny;
if (closing < -SHATTER_SPEED * 0.78f) {
                        if (a.snowmanId != -1) detachFromSnowman(a.id);
                        if (b.snowmanId != -1) detachFromSnowman(b.id);
                        toShatter.push_back(a.id);
                        toShatter.push_back(b.id);
                        continue;
                    }

                    if (a.snowmanId != -1 || b.snowmanId != -1) {
                        if (closing < -240.0f) {
                            if (a.snowmanId != -1) detachFromSnowman(a.id);
                            if (b.snowmanId != -1) detachFromSnowman(b.id);
                        } else {
                            continue;
                        }
                    }

                    float overlap = (minDist - dist) * 0.5f;
                    a.x -= nx * overlap;
                    a.y -= ny * overlap;
                    b.x += nx * overlap;
                    b.y += ny * overlap;

                    if (closing < 0.0f) {
                        float impulse = -(1.0f + 0.42f) * closing * 0.5f;
                        a.vx -= impulse * nx;
                        a.vy -= impulse * ny;
                        b.vx += impulse * nx;
                        b.vy += impulse * ny;
                        spawnBurst((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, 4, 0.35f);
                    }
                }
            }
        }

        for (auto& sm : snowmen) {
            Snowball* base = findBall(sm.ballIds[0]);
            if (!base) continue;
            SnowSurface* surf = (ledge.containsX(base->x) && std::abs(base->y + base->r - ledge.baseY) < 90.0f) ? &ledge : &floor;
            base->y = surf->surfaceY(std::clamp(base->x, surf->x, surf->x + surf->width)) - base->r;
            float curY = base->y;
            float prevR = base->r;
            for (int i = 1; i < sm.count; ++i) {
                if (Snowball* tierBall = findBall(sm.ballIds[i])) {
                    tierBall->x = base->x;
                    tierBall->y = curY - prevR - tierBall->r * 0.78f;
                    curY = tierBall->y;
                    prevR = tierBall->r;
                }
            }
        }

        if (meltingEnabled) {
            for (auto& b : balls) {
                if (!b.grabbed) {
                    b.r -= 0.45f * dt;
                    if (b.r < 5.5f) {
                        toShatter.push_back(b.id);
                    }
                }
            }
        }

        std::sort(toShatter.begin(), toShatter.end());
        toShatter.erase(std::unique(toShatter.begin(), toShatter.end()), toShatter.end());
        for (int id : toShatter) {
            shatterBall(id);
        }

        for (auto& p : particles) {
            p.vy += GRAVITY * 0.65f * dt;
            p.x += p.vx * dt;
            p.y += p.vy * dt;
            p.life -= dt;
        }
        particles.erase(
            std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0.0f; }),
            particles.end()
        );
    }

    void drawSnowflakeIcon(float cx, float cy, float size, Color col) const {
        for (int i = 0; i < 6; ++i) {
            float a = static_cast<float>(i) * (PI_F / 3.0f);
            Vector2 end{cx + std::cos(a) * size, cy + std::sin(a) * size};
            DrawLineEx({cx, cy}, end, 1.8f, col);
            Vector2 mid{cx + std::cos(a) * size * 0.62f, cy + std::sin(a) * size * 0.62f};
            float b1 = a + 0.55f;
            float b2 = a - 0.55f;
            DrawLineEx(mid, {mid.x + std::cos(b1) * size * 0.34f, mid.y + std::sin(b1) * size * 0.34f}, 1.4f, col);
            DrawLineEx(mid, {mid.x + std::cos(b2) * size * 0.34f, mid.y + std::sin(b2) * size * 0.34f}, 1.4f, col);
        }
    }

    void drawSnowmanDetails(const Snowman& sm) {
        if (sm.count < 2) return;
        Snowball* head = findBall(sm.ballIds[sm.count - 1]);
        Snowball* body = findBall(sm.ballIds[sm.count == 3 ? 1 : 0]);
        if (!head || !body) return;

        float hr = head->r;
        float br = body->r;
DrawLineEx({body->x - br * 0.85f, body->y - br * 0.1f}, {body->x - br * 1.95f, body->y - br * 0.65f}, 2.4f, Color{118, 78, 48, 255});
        DrawLineEx({body->x + br * 0.85f, body->y - br * 0.1f}, {body->x + br * 1.95f, body->y - br * 0.65f}, 2.4f, Color{118, 78, 48, 255});

        DrawCircleV({body->x, body->y - br * 0.25f}, std::max(1.8f, br * 0.11f), Color{34, 34, 38, 255});
        DrawCircleV({body->x, body->y + br * 0.25f}, std::max(1.8f, br * 0.11f), Color{34, 34, 38, 255});

        float scarfY = head->y + hr * 0.72f;
        DrawRectangleRounded({head->x - hr * 0.85f, scarfY - 3.0f, hr * 1.7f, 6.5f}, 0.5f, 6, sm.scarfColor);
        DrawRectangleRounded({head->x + hr * 0.25f, scarfY, 6.0f, hr * 0.95f}, 0.4f, 6, sm.scarfColor);

        DrawCircleV({head->x - hr * 0.32f, head->y - hr * 0.15f}, std::max(1.6f, hr * 0.12f), Color{28, 28, 32, 255});
        DrawCircleV({head->x + hr * 0.32f, head->y - hr * 0.15f}, std::max(1.6f, hr * 0.12f), Color{28, 28, 32, 255});

        Vector2 noseA{head->x, head->y + hr * 0.02f};
        Vector2 noseB{head->x, head->y + hr * 0.24f};
        Vector2 noseC{head->x + hr * 0.88f, head->y + hr * 0.12f};
        DrawTriangle(noseA, noseB, noseC, Color{238, 128, 42, 255});

        if (sm.topHat) {
            DrawRectangleRounded({head->x - hr * 0.95f, head->y - hr * 1.02f, hr * 1.9f, 4.5f}, 0.4f, 4, Color{42, 42, 48, 255});
            DrawRectangleRounded({head->x - hr * 0.62f, head->y - hr * 1.78f, hr * 1.24f, hr * 0.82f}, 0.15f, 4, Color{42, 42, 48, 255});
            DrawRectangle(static_cast<int>(head->x - hr * 0.62f), static_cast<int>(head->y - hr * 1.18f), static_cast<int>(hr * 1.24f), 3, sm.scarfColor);
        } else {
            DrawCircleSector({head->x, head->y - hr * 0.72f}, hr * 0.78f, 180.0f, 360.0f, 16, sm.scarfColor);
            DrawRectangleRounded({head->x - hr * 0.84f, head->y - hr * 0.82f, hr * 1.68f, 5.0f}, 0.5f, 4, Color{240, 240, 244, 255});
            DrawCircleV({head->x, head->y - hr * 1.52f}, std::max(3.0f, hr * 0.24f), Color{240, 240, 244, 255});
        }
    }

    void draw() {
        BeginDrawing();
        ClearBackground(Color{33, 32, 30, 255});

        for (const auto& f : flakes) {
            unsigned char alpha = static_cast<unsigned char>(105 + f.depth * 145);
            DrawCircleV({f.x, f.y}, f.r, Color{238, 244, 252, alpha});
        }

        const char* greeting = "Happy holidays";
        int gWidth = MeasureText(greeting, 42);
        DrawText(greeting, (SCREEN_W - gWidth) / 2, static_cast<int>(promptBox.y) - 102, 42, Color{236, 232, 224, 255});

        DrawRectangleRounded(promptBox, 0.16f, 16, Color{46, 45, 42, 255});
        DrawRectangleRoundedLinesEx(promptBox, 0.16f, 16, 1.5f, Color{72, 70, 66, 255});
        DrawText("How can I help you today?", static_cast<int>(promptBox.x) + 24, static_cast<int>(promptBox.y) + 24, 20, Color{148, 144, 136, 255});

        Rectangle sendBtn{promptBox.x + promptBox.width - 48.0f, promptBox.y + promptBox.height - 46.0f, 34.0f, 34.0f};
        DrawRectangleRounded(sendBtn, 0.3f, 8, Color{217, 119, 87, 255});
        DrawTriangle(
            {sendBtn.x + 17.0f, sendBtn.y + 9.0f},
            {sendBtn.x + 10.0f, sendBtn.y + 23.0f},
            {sendBtn.x + 24.0f, sendBtn.y + 23.0f},
            Color{255, 255, 255, 255}
        );

        ledge.draw();
        floor.draw();

        for (const auto& b : balls) {
            DrawCircleV({b.x + 2.0f, b.y + 3.0f}, b.r, Color{15, 18, 24, 70});
            DrawCircleV({b.x, b.y}, b.r, Color{236, 243, 252, 255});
            DrawCircleV({b.x - b.r * 0.28f, b.y - b.r * 0.28f}, b.r * 0.42f, Color{255, 255, 255, 190});
            DrawCircleLinesV({b.x, b.y}, b.r, Color{204, 218, 234, 190});
        }

        for (const auto& sm : snowmen) {
            drawSnowmanDetails(sm);
        }

        for (const auto& p : particles) {
            float t = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
            Color c = p.color;
            c.a = static_cast<unsigned char>(255 * t);
            DrawCircleV({p.x, p.y}, p.r * t, c);
        }
if (frostAlpha > 0.01f) {
            unsigned char fa = static_cast<unsigned char>(frostAlpha * 255.0f);
            DrawRectangleGradientV(0, 0, SCREEN_W, 85, Color{220, 236, 255, fa}, Color{220, 236, 255, 0});
            DrawRectangleGradientV(0, SCREEN_H - 85, SCREEN_W, 85, Color{220, 236, 255, 0}, Color{220, 236, 255, fa});
            DrawRectangleGradientH(0, 0, 85, SCREEN_H, Color{220, 236, 255, fa}, Color{220, 236, 255, 0});
            DrawRectangleGradientH(SCREEN_W - 85, 0, 85, SCREEN_H, Color{220, 236, 255, 0}, Color{220, 236, 255, fa});
        }

        bool hoverBtn = CheckCollisionPointRec(GetMousePosition(), snowToggleBtn);
        DrawRectangleRounded(snowToggleBtn, 0.35f, 10, hoverBtn ? Color{64, 62, 58, 255} : Color{46, 45, 42, 235});
        DrawRectangleRoundedLinesEx(snowToggleBtn, 0.35f, 10, 1.2f, Color{88, 86, 82, 255});
        Color iconCol = (level == SnowLevel::Off) ? Color{130, 130, 130, 255} : Color{180, 220, 255, 255};
        drawSnowflakeIcon(snowToggleBtn.x + 22.0f, snowToggleBtn.y + 18.0f, 8.5f, iconCol);
        DrawText(levelLabel(), static_cast<int>(snowToggleBtn.x) + 38, static_cast<int>(snowToggleBtn.y) + 10, 16, Color{230, 228, 222, 255});

        std::string status = "Hover: Clear  |  LMB Drag: Roll/Grab/Stack  |  RMB Drag: Build Ramp  |  M: Melt (";
        status += meltingEnabled ? "On" : "Off";
        status += ")  |  F: Reduced Motion (";
        status += reducedMotion ? "On" : "Off";
        status += ")  |  R: Reset  |  Snowmen: " + std::to_string(snowmen.size());
        DrawText(status.c_str(), 18, SCREEN_H - 22, 14, Color{168, 166, 160, 220});

        EndDrawing();
    }
};

}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "Claude Snow Sandbox");
    SetTargetFPS(60);

    Sim sim;
    sim.init();

    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.033f);
        sim.update(dt);
        sim.draw();
    }

    CloseWindow();
    return 0;
}

