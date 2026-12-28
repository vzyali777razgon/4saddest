#pragma once
// Программный 3D-рендер ручек, винтов и корпусов педалей: карта высот + освещение.
// Без JUCE, на выходе предумноженный ARGB (0xAARRGGBB).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sad::r3d
{
struct Rgb { float r = 0, g = 0, b = 0; };
inline Rgb rgb (uint32_t c) { return { ((c >> 16) & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, (c & 255) / 255.0f }; }
inline Rgb operator* (Rgb a, float k) { return { a.r * k, a.g * k, a.b * k }; }
inline Rgb operator+ (Rgb a, Rgb b) { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
inline Rgb mix (Rgb a, Rgb b, float t) { return a * (1 - t) + b * t; }
inline float sat (float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
inline float smooth (float a, float b, float x) { const float t = sat ((x - a) / (b - a)); return t * t * (3 - 2 * t); }

struct Vec { float x, y, z; };
inline Vec norm (Vec v) { const float l = std::sqrt (v.x * v.x + v.y * v.y + v.z * v.z); return { v.x / l, v.y / l, v.z / l }; }
inline float dot (Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static const Vec kLight = norm ({ -0.45f, -0.70f, 0.62f });
static const Vec kHalf  = norm ({ -0.225f, -0.35f, 0.91f });

struct Image
{
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    Image (int width, int height) : w (width), h (height), px ((size_t) (width * height), 0) {}
    // наложение цвета с прозрачностью поверх уже нарисованного
    void over (int x, int y, Rgb c, float a)
    {
        if (a <= 0) return;
        a = sat (a);
        uint32_t& d = px[(size_t) (y * w + x)];
        const float da = ((d >> 24) & 255) / 255.0f, k = 1 - a;
        const float oa = a + da * k;
        const float r = sat (c.r) * a + ((d >> 16) & 255) / 255.0f * k;
        const float g = sat (c.g) * a + ((d >> 8) & 255) / 255.0f * k;
        const float b = sat (c.b) * a + (d & 255) / 255.0f * k;
        d = ((uint32_t) (oa * 255 + 0.5f) << 24) | ((uint32_t) (r * 255 + 0.5f) << 16)
          | ((uint32_t) (g * 255 + 0.5f) << 8) | (uint32_t) (b * 255 + 0.5f);
    }
};

inline float hashf (int x, int y)
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}
inline float noise (float x, float y)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    const float a = hashf (xi, yi), b = hashf (xi + 1, yi), c = hashf (xi, yi + 1), d = hashf (xi + 1, yi + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float fbm (float x, float y) { return 0.55f * noise (x, y) + 0.3f * noise (x * 2.1f, y * 2.1f) + 0.15f * noise (x * 4.3f, y * 4.3f); }

inline Rgb shade (Rgb base, Vec n, float specPow, float specAmt, float ambient = 0.42f)
{
    const float diff = std::max (0.0f, dot (n, kLight));
    const float spec = std::pow (std::max (0.0f, dot (n, kHalf)), specPow) * specAmt;
    return base * (ambient + (1.0f - ambient) * diff * 1.35f) + Rgb { spec, spec, spec };
}

//==============================================================================
struct KnobStyle
{
    uint32_t body = 0x1c1c1f;     // корпус с насечкой
    uint32_t cap = 0xd8a94a;      // шляпка
    uint32_t pointer = 0xffffff;  // указатель
    int ridges = 24;              // 0 = гладкий бок
    int capType = 0;              // 0 шлифованный металл, 1 глянцевый купол, 2 матовый
    float capRadius = 0.60f;
};

// size: сторона картинки в пикселях; диаметр ручки = 0.82 * size; angle в радианах (0 = вверх, по часовой)
inline Image renderKnob (int size, const KnobStyle& st, float angle)
{
    Image img (size, size);
    const float cx = size * 0.5f, cy = size * 0.47f, R = size * 0.41f, px = 1.0f / R;
    const Rgb body = rgb (st.body), cap = rgb (st.cap), ptr = rgb (st.pointer);
    const float sinA = std::sin (angle), cosA = std::cos (angle);

    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            const float dx = (x + 0.5f - cx) / R, dy = (y + 0.5f - cy) / R;
            const float r = std::sqrt (dx * dx + dy * dy);

            // мягкая тень под ручкой
            const float sr = std::sqrt ((dx - 0.07f) * (dx - 0.07f) + (dy - 0.17f) * (dy - 0.17f));
            const float shadow = (1 - smooth (0.82f, 1.2f, sr)) * 0.55f;
            if (shadow > 0) img.over (x, y, { 0, 0, 0 }, shadow);
            if (r > 1.0f + px) continue;

            const float rx = r > 0 ? dx / r : 0, ry = r > 0 ? dy / r : 0;
            const float theta = std::atan2 (dx, -dy);

            // юбка: скошенный фланец
            {
                const float slope = r > 0.9f ? smooth (0.9f, 1.0f, r) * 1.6f : -0.15f;
                const Vec n = norm ({ rx * slope, ry * slope, 1 });
                img.over (x, y, shade (body * 0.8f, n, 30, 0.35f), sat ((1.0f - r) / px + 0.5f));
            }
            // корпус с насечкой (насечка крутится вместе с ручкой)
            float edge = 0.84f;
            float wave = 0, dwave = 0;
            if (st.ridges > 0)
            {
                wave = std::cos (st.ridges * (theta - angle));
                dwave = -std::sin (st.ridges * (theta - angle));
                edge += 0.028f * wave;
            }
            if (r < edge + px)
            {
                const float side = smooth (edge - 0.17f, edge, r);
                const float tx = -ry, ty = rx;
                const float twist = st.ridges > 0 ? dwave * side * -0.9f : 0.0f;
                const Vec n = norm ({ rx * side * 1.7f + tx * twist, ry * side * 1.7f + ty * twist, 1 });
                Rgb c = shade (body * (1.0f + 0.12f * wave * side), n, 22, 0.45f);
                // контактная тень у шляпки
                c = c * (1.0f - 0.45f * (1 - smooth (st.capRadius, st.capRadius + 0.09f, r)));
                img.over (x, y, c, sat ((edge - r) / px + 0.5f));
            }
            // шляпка
            if (r < st.capRadius + px)
            {
                const float bev = smooth (st.capRadius - 0.09f, st.capRadius, r);
                Rgb c;
                if (st.capType == 0)        // шлифованный металл: конические блики и риски
                {
                    const Vec n = norm ({ rx * bev * 1.5f + dx * 0.05f, ry * bev * 1.5f + dy * 0.05f, 1 });
                    const float a = std::atan2 (dy, dx);
                    const float cone = 0.5f + 0.5f * std::cos (2 * (a + 2.2f));
                    const float brush = noise (r * R * 0.9f, 3.0f) - 0.5f;
                    c = shade (cap, n, 40, 0.5f, 0.6f) * (0.78f + 0.45f * cone * cone + 0.14f * brush);
                }
                else if (st.capType == 1)   // глянцевый купол
                {
                    const float k = 0.75f;
                    const Vec n = norm ({ dx * k + rx * bev, dy * k + ry * bev, 1 });
                    c = shade (cap, n, 60, 0.85f);
                }
                else                        // матовый с лёгкой чашей
                {
                    const Vec n = norm ({ -dx * 0.35f + rx * bev * 1.4f, -dy * 0.35f + ry * bev * 1.4f, 1 });
                    c = shade (cap * (0.94f + 0.12f * noise (dx * R * 0.6f, dy * R * 0.6f)), n, 8, 0.12f, 0.55f);
                }
                img.over (x, y, c, sat ((st.capRadius - r) / px + 0.5f));
            }
            // указатель: вытянутая капля из центра к краю
            {
                const float along = dx * sinA - dy * cosA;
                const float across = dx * cosA + dy * sinA;
                const float t = sat ((along - 0.22f) / 0.54f);
                const float ax = along - (0.22f + 0.54f * t);
                const float d = std::sqrt (ax * ax + across * across) - (0.035f + 0.035f * t);
                if (d < px * 3)
                {
                    img.over (x, y, { 0, 0, 0 }, sat (-(d - 2.2f * px) / px) * 0.45f);
                    img.over (x, y, ptr * (1.0f - 0.25f * sat (across * 14 + 0.3f)), sat (-d / px + 0.5f));
                }
            }
        }
    return img;
}

inline Image renderScrew (int size, float angle, uint32_t metal = 0xb9bec6)
{
    Image img (size, size);
    const float c = size * 0.5f, R = size * 0.40f, px = 1 / R;
    const Rgb m = rgb (metal);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            const float dx = (x + 0.5f - c) / R, dy = (y + 0.5f - c) / R, r = std::sqrt (dx * dx + dy * dy);
            const float sr = std::sqrt ((dx - 0.08f) * (dx - 0.08f) + (dy - 0.18f) * (dy - 0.18f));
            img.over (x, y, { 0, 0, 0 }, (1 - smooth (0.9f, 1.25f, sr)) * 0.5f);
            if (r > 1 + px) continue;
            const Vec n = norm ({ dx * 0.8f, dy * 0.8f, 1 });
            Rgb col = shade (m, n, 30, 0.6f);
            const float a1 = std::abs (dx * std::sin (angle) + dy * std::cos (angle));
            const float a2 = std::abs (dx * std::cos (angle) - dy * std::sin (angle));
            if (std::min (a1, a2) < 0.13f && r < 0.66f) col = col * 0.32f;   // крестовой шлиц
            img.over (x, y, col, sat ((1 - r) / px + 0.5f));
        }
    return img;
}

//==============================================================================
enum class Material { Studs, Carbon, Wood, Hammered, Powder, Brushed, Lava, Mesh, Leather, Enamel, Clouds, Gloss, Spots, Ribbed };

inline float roundedDist (float x, float y, float w, float h, float rad)   // < 0 внутри
{
    const float qx = std::abs (x - w * 0.5f) - (w * 0.5f - rad);
    const float qy = std::abs (y - h * 0.5f) - (h * 0.5f - rad);
    const float ox = std::max (qx, 0.0f), oy = std::max (qy, 0.0f);
    return std::sqrt (ox * ox + oy * oy) + std::min (std::max (qx, qy), 0.0f) - rad;
}

// Корпус педали: w x h логических пикселей, отрисовка в масштабе s
inline Image renderEnclosure (int w, int h, float s, Material mat, uint32_t colour, uint32_t accent)
{
    Image img ((int) (w * s), (int) (h * s));
    const Rgb base = rgb (colour), acc = rgb (accent);
    const float rad = 24.0f, bevel = 13.0f, px = 1.0f / s;

    for (int iy = 0; iy < img.h; ++iy)
        for (int ix = 0; ix < img.w; ++ix)
        {
            const float x = (ix + 0.5f) * px, y = (iy + 0.5f) * px;
            const float d = roundedDist (x, y, (float) w, (float) h, rad);
            if (d > px) continue;

            float hx = 0, hy = 0, gloss = 0.22f, power = 24.0f, glow = 0;
            Rgb c = base;
            switch (mat)
            {
                case Material::Studs:
                {
                    const float u = std::fmod (x + y, 28.0f) - 14.0f, v = std::fmod (x - y + 2800.0f, 28.0f) - 14.0f;
                    const float m = std::max (std::abs (u), std::abs (v));
                    if (m < 12.0f) { const bool a = std::abs (u) > std::abs (v); hx = a ? (u > 0 ? 0.55f : -0.55f) : (v > 0 ? 0.55f : -0.55f); hy = a ? (u > 0 ? 0.55f : -0.55f) : (v > 0 ? -0.55f : 0.55f); }
                    else c = c * 0.6f;
                    gloss = 0.3f;
                    break;
                }
                case Material::Carbon:
                {
                    const int cx = (int) (x / 7.0f), cy = (int) (y / 7.0f);
                    const bool horiz = ((cx + cy) & 3) < 2;
                    const float f = std::fmod (horiz ? y : x, 7.0f) / 7.0f - 0.5f;
                    if (horiz) hy = f * 0.9f; else hx = f * 0.9f;
                    c = c * (horiz ? 1.25f : 0.8f);
                    gloss = 0.18f;
                    break;
                }
                case Material::Wood:
                {
                    const float warp = fbm (x * 0.006f, y * 0.0025f) * 60.0f;
                    const float ring = 0.5f + 0.5f * std::sin ((x + warp) * 0.19f);
                    c = mix (c * 0.72f, c * 1.18f, ring * ring) * (0.9f + 0.2f * noise (x * 0.9f, y * 0.06f));
                    gloss = 0.3f; power = 40;
                    break;
                }
                case Material::Hammered:
                {
                    const float e = 1.5f;
                    hx = (noise ((x + e) * 0.07f, y * 0.07f) - noise ((x - e) * 0.07f, y * 0.07f)) * 0.8f;
                    hy = (noise (x * 0.07f, (y + e) * 0.07f) - noise (x * 0.07f, (y - e) * 0.07f)) * 0.8f;
                    gloss = 0.18f; power = 18;
                    break;
                }
                case Material::Powder:
                    hx = (hashf (ix, iy) - 0.5f) * 0.35f; hy = (hashf (iy, ix + 91) - 0.5f) * 0.35f;
                    break;
                case Material::Brushed:
                {
                    const float streak = noise (x * 0.02f, y * 1.7f) - 0.5f + 0.6f * (noise (x * 0.1f, y * 2.9f) - 0.5f);
                    c = c * (1.0f + 0.16f * streak + 0.14f * std::sin (x * 0.016f + 0.7f));
                    gloss = 0.3f; power = 14;
                    break;
                }
                case Material::Lava:
                {
                    const float n = fbm (x * 0.018f, y * 0.018f);
                    const float crack = 1.0f - smooth (0.0f, 0.035f, std::abs (n - 0.5f));
                    const float heat = smooth (0.25f, 1.0f, y / h);
                    c = c * (0.7f + 0.6f * fbm (x * 0.07f, y * 0.07f));
                    c = mix (c, acc, crack * heat * 0.9f);
                    glow = crack * heat * 0.6f + (1 - smooth (0.0f, 26.0f, -d)) * 0.35f;
                    break;
                }
                case Material::Mesh:
                {
                    const float u = std::fmod (x + (((int) (y / 8.0f)) & 1) * 4.0f, 8.0f) - 4.0f, v = std::fmod (y, 8.0f) - 4.0f;
                    const float q = std::sqrt (u * u + v * v);
                    if (q < 2.4f) { c = c * 0.42f; }
                    else if (q < 3.6f) { hx = -u * 0.22f; hy = -v * 0.22f; }
                    gloss = 0.35f;
                    break;
                }
                case Material::Leather:
                {
                    const float e = 1.2f, f = 0.19f;
                    hx = (fbm ((x + e) * f, y * f) - fbm ((x - e) * f, y * f)) * 1.8f;
                    hy = (fbm (x * f, (y + e) * f) - fbm (x * f, (y - e) * f)) * 1.8f;
                    gloss = 0.16f; power = 12;
                    break;
                }
                case Material::Enamel:
                    c = c * (0.97f + 0.06f * fbm (x * 0.02f, y * 0.02f));
                    gloss = 0.4f; power = 60;
                    break;
                case Material::Clouds:
                {
                    const float n = fbm (x * 0.012f, y * 0.019f);
                    c = mix (c, { 1, 0.97f, 1 }, smooth (0.48f, 0.78f, n) * 0.8f);
                    c = mix (c, acc, smooth (0.55f, 1.0f, y / h) * 0.28f);
                    break;
                }
                case Material::Gloss:
                    gloss = 0.55f; power = 50;
                    break;
                case Material::Spots:
                {
                    const float n = fbm (x * 0.021f + 3.0f, y * 0.021f);
                    c = mix (c, rgb (0x2a2826), smooth (0.60f, 0.625f, n));
                    hx = (hashf (ix, iy) - 0.5f) * 0.2f; hy = (hashf (iy, ix) - 0.5f) * 0.2f;
                    break;
                }
                case Material::Ribbed:
                    hx = std::sin (x * 0.52f) * 0.55f;
                    gloss = 0.35f;
                    break;
            }

            // общий объём: светлее сверху, темнее снизу
            c = c * (1.12f - 0.28f * (y / h));

            const float inner = -d;
            if (inner < bevel)
            {
                // нормаль фаски из градиента расстояния
                const float e = 0.8f;
                const float gx = roundedDist (x + e, y, (float) w, (float) h, rad) - roundedDist (x - e, y, (float) w, (float) h, rad);
                const float gy = roundedDist (x, y + e, (float) w, (float) h, rad) - roundedDist (x, y - e, (float) w, (float) h, rad);
                const float k = 1.0f - inner / bevel, slope = k * k * 2.6f;
                const float len = std::sqrt (gx * gx + gy * gy) + 1.0e-6f;
                hx = hx * (1 - k) + gx / len * slope;
                hy = hy * (1 - k) + gy / len * slope;
                gloss = std::max (gloss, 0.45f);
            }
            const Vec n = norm ({ hx, hy, 1 });
            // плоская поверхность сохраняет свой цвет, наклоны дают свет и тень
            const float lit = 1.0f + (dot (n, kLight) - kLight.z) * 0.95f;
            const float spec = std::max (0.0f, std::pow (std::max (0.0f, dot (n, kHalf)), power) - std::pow (kHalf.z, power)) * gloss * 1.6f;
            Rgb out = c * std::max (0.25f, lit) + Rgb { spec, spec, spec };
            if (glow > 0) out = out + acc * glow;
            if (inner < 1.6f) out = out * 0.55f;
            img.over (ix, iy, out, sat (-d * s + 0.5f));
        }
    return img;
}
} // namespace sad::r3d
