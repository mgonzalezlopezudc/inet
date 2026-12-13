// SPDX-License-Identifier: LGPL-3.0-or-later
// Procedural 3D OpenSceneGraph scenery, gantries, vehicles, and co-registered
// INET PhysicalEnvironment XML for the ITS-G5 European motorway interchange showcase.
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <osg/BlendFunc>
#include <osg/Depth>
#include <osg/Geode>
#include <osg/Geometry>
#include <osg/MatrixTransform>
#include <osg/Texture2D>
#include <osgDB/WriteFile>

using Point = osg::Vec3;
using Color = osg::Vec4;
constexpr double TAU = 6.283185307179586;
const Point UP(0, 0, 1);
const Point X(1, 0, 0);
const Point Y(0, 1, 0);

static Color rgb(int hex, float brightness = 1.0f, float alpha = 1.0f)
{
    return Color(std::clamp(((hex >> 16) & 255) * brightness / 255.0f, 0.0f, 1.0f),
                 std::clamp(((hex >> 8) & 255) * brightness / 255.0f, 0.0f, 1.0f),
                 std::clamp((hex & 255) * brightness / 255.0f, 0.0f, 1.0f),
                 alpha);
}

static Point radial(double angle)
{
    return Point(std::cos(angle), std::sin(angle), 0);
}

static float blend(float a, float b, float t) { return a + (b - a) * t; }

struct Mesh {
    osg::ref_ptr<osg::Vec3Array> positions = new osg::Vec3Array();
    osg::ref_ptr<osg::Vec4Array> colors = new osg::Vec4Array();

    void triangle(Point a, Point b, Point c, Color ca, Color cb, Color cc)
    {
        positions->push_back(a);
        positions->push_back(b);
        positions->push_back(c);
        colors->push_back(ca);
        colors->push_back(cb);
        colors->push_back(cc);
    }

    void quad(Point a, Point b, Point c, Point d, Color low, Color high)
    {
        triangle(a, b, c, low, low, high);
        triangle(c, d, a, high, high, low);
    }

    void quad(Point a, Point b, Point c, Point d, Color c0)
    {
        quad(a, b, c, d, c0, c0);
    }

    void weather(osg::Geometry& geometry, bool translucent, float scale = 12.0f)
    {
        constexpr int size = 512;
        std::mt19937 noise{42};
        std::vector<float> grain(size * size, 0.0f);
        for (int step : {1, 3, 12, 48, 96}) {
            int pitch = size / step;
            std::vector<float> grid(pitch * pitch);
            for (auto& sample : grid)
                sample = int(noise() % 101) - 50;
            for (int y = 0; y < size; y++) {
                for (int x = 0; x < size; x++) {
                    double u = double(x) * pitch / size, v = double(y) * pitch / size;
                    int i = int(u), j = int(v);
                    auto row = [&](int k) {
                        auto p = &grid[(k % pitch) * pitch];
                        return p[i] * (1 - u + i) + p[(i + 1) % pitch] * (u - i);
                    };
                    grain[y * size + x] += (row(j) * (1 - v + j) + row(j + 1) * (v - j)) / std::pow(step, 0.35);
                }
            }
        }
        auto image = new osg::Image();
        image->allocateImage(size, size, 1, GL_LUMINANCE, GL_UNSIGNED_BYTE);
        for (int i = 0; i < size * size; i++)
            image->data()[i] = static_cast<unsigned char>(std::clamp(232.0f + grain[i] * (translucent ? 0.85f : 0.30f), 0.0f, 255.0f));
        auto texture = new osg::Texture2D(image);
        texture->setWrap(osg::Texture::WRAP_S, osg::Texture::REPEAT);
        texture->setWrap(osg::Texture::WRAP_T, osg::Texture::REPEAT);
        texture->setFilter(osg::Texture::MIN_FILTER, osg::Texture::LINEAR_MIPMAP_LINEAR);
        geometry.getOrCreateStateSet()->setTextureAttributeAndModes(0, texture);
        auto uv = new osg::Vec2Array();
        for (const auto& p : *positions)
            uv->push_back(osg::Vec2(p.x() + p.z(), p.y() + p.z()) / scale);
        geometry.setTexCoordArray(0, uv);
    }

    void attach(osg::Geode& node, bool translucent, bool textured = false, float texScale = 12.0f)
    {
        if (positions->empty())
            return;
        auto geometry = new osg::Geometry();
        geometry->setVertexArray(positions);
        geometry->setColorArray(colors, osg::Array::BIND_PER_VERTEX);
        geometry->addPrimitiveSet(new osg::DrawArrays(GL_TRIANGLES, 0, positions->size()));
        if (textured)
            weather(*geometry, translucent, texScale);
        if (translucent) {
            auto state = geometry->getOrCreateStateSet();
            state->setAttributeAndModes(new osg::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA));
            state->setAttributeAndModes(new osg::Depth(osg::Depth::LEQUAL, 0, 1, false));
            state->setRenderingHint(osg::StateSet::TRANSPARENT_BIN);
        }
        node.addDrawable(geometry);
    }
};

struct Model {
    Mesh solid, soft, surfaces, patina;
    osg::ref_ptr<osg::Group> root = new osg::Group();

    void save(const char *file)
    {
        osg::ref_ptr<osg::Geode> node = new osg::Geode();
        node->getOrCreateStateSet()->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
        root->addChild(node);
        solid.attach(*node, false);
        surfaces.attach(*node, false, true, 12.0f);
        patina.attach(*node, true, true, 9.0f);
        soft.attach(*node, true);
        if (!osgDB::writeNodeFile(*root, file, new osgDB::Options("Compressor=zlib")))
            throw std::runtime_error(file);
    }

    void shade(Point center, Point u, Point v, int tint, float opacity)
    {
        Color core = rgb(tint), edge = core;
        core.a() = opacity;
        edge.a() = 0.0f;
        auto rim = [&](double t) { return center + u * std::cos(t) + v * std::sin(t); };
        for (int i = 0; i < 24; i++)
            soft.triangle(center, rim(i * TAU / 24), rim((i + 1) * TAU / 24), core, edge, edge);
    }

    void box(Point center, float width, float depth, float height, int tint, Mesh *target = nullptr)
    {
        Mesh& m = target ? *target : solid;
        auto x = X * (width / 2), y = Y * (depth / 2), z = UP * (height / 2);
        auto face = [&](Point p, Point u, Point v, float light) {
            m.quad(p - u - v, p + u - v, p + u + v, p - u + v,
                   rgb(tint, light * (v.z() ? 0.92f : 1.0f)), rgb(tint, light));
        };
        face(center + x, y, z, 0.88f);
        face(center - x, -y, z, 0.72f);
        face(center + y, -x, z, 0.96f);
        face(center - y, x, z, 0.78f);
        face(center + z, x, y, 1.12f);
        face(center - z, x, -y, 0.56f);
    }

    void rod(Point a, Point b, float radius, int tint, int count = 8, Mesh *target = nullptr)
    {
        Mesh& m = target ? *target : solid;
        auto axis = b - a;
        auto u = axis ^ (std::abs(axis.x()) < std::abs(axis.z()) ? X : UP);
        u.normalize();
        auto v = axis ^ u;
        v.normalize();
        auto rim = [&](double t) { return (u * std::cos(t) + v * std::sin(t)) * radius; };
        for (int i = 0; i < count; i++) {
            auto p = rim(i * TAU / count), q = rim((i + 1) * TAU / count);
            auto color = rgb(tint, 0.85f + 0.15f * std::sin(i * TAU / count));
            m.quad(a + p, a + q, b + q, b + p, color, color);
            m.triangle(b, b + p, b + q, color, color, color);
            m.triangle(a, a + q, a + p, color, color, color);
        }
    }
};

// Parametric car mesh matching generate.cc (4.5 m envelope, zMin = 0)
struct Car : Model {
    bool estate;
    bool patrol;
    bool hazardLights;
    int paint;
    static constexpr float AXLE = 1.35f;
    static constexpr float RADIUS = 0.329f;
    static constexpr int TRIM = 0x202426;

    Car(bool estate, int paint, bool patrol = false, bool hazardLights = false)
        : estate(estate), patrol(patrol), hazardLights(hazardLights), paint(paint) {}

    template<typename Surface, typename Finish>
    void panel(int columns, int rows, Surface point, Finish color)
    {
        for (int i = 0; i < columns; i++) {
            for (int j = 0; j < rows; j++) {
                float u = float(i) / columns, v = float(j) / rows;
                float r = float(i + 1) / columns, t = float(j + 1) / rows;
                auto a = point(u, v), b = point(r, v), c = point(r, t), d = point(u, t);
                solid.triangle(a, b, c, color(u, v), color(r, v), color(r, t));
                solid.triangle(c, d, a, color(r, t), color(u, t), color(u, v));
            }
        }
    }

    void wheel(int s, float x)
    {
        Point center(x, s * 0.785f, RADIUS);
        auto rim = [&](float angle, float radius, float offset) {
            return center + Point(std::cos(angle) * radius, s * offset, std::sin(angle) * radius);
        };
        auto ring = [&](float r1, float y1, float r2, float y2, int tint) {
            panel(48, 1, [&](float u, float v) { return rim(TAU * u, blend(r1, r2, v), blend(y1, y2, v)); },
                  [&](float u, float v) { return rgb(tint, 0.81f + 0.18f * std::sin(u * TAU) + 0.11f * v); });
        };
        panel(24, 1, [&](float u, float v) { return rim(TAU * u / 2, 0.38f * v, -0.128f); },
              [](float, float) { return rgb(0x121314); });
        ring(0.302f, -0.107f, RADIUS, -0.077f, 0x252728);
        ring(RADIUS, -0.077f, RADIUS, 0.077f, 0x191b1d);
        ring(RADIUS, 0.077f, 0.313f, 0.102f, 0x262829);
        ring(0.313f, 0.102f, 0.286f, 0.112f, 0x343536);
        ring(0.286f, 0.112f, 0.235f, 0.106f, 0x242627);
        ring(0.235f, 0.106f, 0.218f, 0.109f, 0xc3c6c6);
        ring(0.218f, 0.109f, 0.218f, 0.052f, 0x46494a);
        ring(0.218f, 0.052f, 0.0f, 0.052f, 0x181a1b);
        box(center + Point(-0.129f, s * 0.078f, 0.008f), 0.065f, 0.018f, 0.147f, 0x535658);
        for (int i = 0; i < 5; i++) {
            float angle = TAU * i / 5;
            for (int k : {-1, 1}) {
                auto p = [&](float radius, float offset, float y) { return rim(angle + k * offset, radius, y); };
                auto a = p(0.046f, 0.0f, 0.111f), b = p(0.052f, 0.42f, 0.11f);
                auto c = p(0.224f, 0.29f, 0.105f), d = p(0.224f, 0.175f, 0.105f);
                solid.quad(a, b, c, d, rgb(0x929697), rgb(0xd2d5d6));
                solid.quad(b, b - Y * (0.024f * s), c - Y * (0.024f * s), c, rgb(0x414446), rgb(0x66696b));
            }
            rod(rim(angle, 0.038f, 0.11f), rim(angle, 0.038f, 0.118f), 0.007f, TRIM, 6);
        }
        rod(center, center + Y * (s * 0.112f), 0.056f, 0x85898a, 24);
        rod(center + Y * (s * 0.112f), center + Y * (s * 0.115f), 0.027f, TRIM, 24);
        shade(Point(x, center.y(), 0.029f), X * 0.48f, Y * 0.28f, 0x070809, 0.82f);
    }

    float belt(float x) const
    {
        float nose = std::max(0.f, x - 1.12f);
        return 0.935f - 0.032f * x - 0.105f * nose * nose;
    }

    float flank(float x, float z) const
    {
        float dx = std::abs(x) - AXLE;
        return 0.897f + 0.031f * std::exp(-dx * dx * 6) - 0.07f * std::pow((z - 0.62f) / 0.52f, 2)
               - 0.149f * std::pow(std::abs(x) / 2.10f, 15);
    }

    void side(int s)
    {
        auto at = [&](float x, float z, float extra = 0.0f) { return Point(x, s * (flank(x, z) + extra), z); };
        auto arch = [](float x) {
            float dx = std::abs(std::abs(x) - AXLE);
            return dx < 0.374f ? RADIUS + std::sqrt(0.374f * 0.374f - dx * dx) : 0.18f;
        };
        const float levels[] = {0.18f, 0.225f, 0.29f, 0.46f, 0.675f, 0.733f, 0.751f, 0.803f};
        const float light[] = {0.32f, 0.55f, 0.73f, 0.64f, 0.89f, 0.80f, 1.02f, 0.91f};
        for (int i = 0; i < 8; i++) {
            int bandTint = (i == 0) ? TRIM : (patrol && (i == 3 || i == 4) ? 0xf5b718 : paint);
            panel(160, 1, [&](float u, float v) {
                float x = blend(-2.10f, 2.10f, u);
                float z = blend(levels[i], i == 7 ? belt(x) : levels[i + 1], v);
                return at(x, std::max(std::min(z, belt(x)), arch(x)));
            }, [&](float u, float v) {
                return rgb(bandTint, blend(light[i], i == 7 ? 1.10f : light[i + 1], v) * (0.94f + 0.06f * std::cos(8 * u)));
            });
        }
        for (float x : {-AXLE, AXLE}) {
            auto lip = [&](float angle, float radius, float inset) {
                return at(x + radius * std::cos(angle), RADIUS + radius * std::sin(angle), inset);
            };
            for (int i = 0; i < 36; i++) {
                float a = i * TAU / 72, b = (i + 1) * TAU / 72;
                solid.quad(lip(a, 0.369f, -0.23f), lip(b, 0.369f, -0.23f), lip(b, 0.369f, 0.0f), lip(a, 0.369f, 0.0f), rgb(0x101112), rgb(TRIM));
                solid.quad(lip(a, 0.369f, 0.005f), lip(b, 0.369f, 0.005f), lip(b, 0.392f, 0.006f), lip(a, 0.392f, 0.006f),
                           rgb(paint, 0.54f), rgb(paint, 1.03f));
            }
            for (float dx : {-0.372f, 0.372f}) {
                auto p = at(x + dx, 0.18f), q = at(x + dx, RADIUS);
                solid.quad(p, q, q - Y * (s * 0.23f), p - Y * (s * 0.23f), rgb(TRIM), rgb(TRIM));
            }
            wheel(s, x);
        }
        auto mirror = Point(0.81f, s * 0.993f, 1.02f);
        rod(at(0.835f, 0.925f), mirror, 0.035f, TRIM);
        panel(20, 8, [&](float u, float v) {
            float t = (v - 0.5f) * TAU / 2;
            return mirror + Point(0.087f * std::cos(TAU * u) * std::cos(t), 0.125f * std::sin(TAU * u) * std::cos(t), 0.068f * std::sin(t));
        }, [&](float, float v) { return rgb(v < 0.49f ? TRIM : paint, 0.5f + v * 0.57f); });
    }

    void cabin(int s)
    {
        float rear = estate ? -1.99f : -1.69f;
        float header = estate ? -1.62f : -0.89f;
        float roof = estate ? 1.493f : 1.421f;
        auto edge = [&](float x) { return Point(x, s * flank(x, belt(x)), belt(x)); };
        auto rail = [&](float x) {
            float t = (x - header) / (0.32f - header);
            return Point(x, s * 0.683f, roof - 0.032f - 0.072f * std::pow(2 * t - 1, 2) - 0.02f * std::pow(2 * t - 1, 8));
        };
        auto glass = [&](float u, float v) {
            auto low = edge(blend(rear, 1.12f, u)), high = rail(blend(header, 0.32f, u));
            auto p = low * (1 - v) + high * v;
            float curve = v * (1 - v);
            p.y() += s * 0.103f * curve;
            p.z() += 0.166f * curve;
            return p;
        };
        panel(52, 16, glass, [&](float u, float v) {
            float reflection = 0.13f * std::tanh(27 * (v - 0.56f + 0.13f * std::sin(8 * u)));
            return rgb(0x697880, 0.50f + 0.44f * v + reflection + 0.07f * std::sin(11 * u + v));
        });
        for (int i = 0; i < 24; i++) {
            float a = i / 24.f, b = (i + 1) / 24.f;
            rod(glass(a, 0), glass(b, 0), 0.022f, TRIM, 6);
            rod(glass(a, 1) + UP * 0.015f + Y * (s * 0.014f), glass(b, 1) + UP * 0.015f + Y * (s * 0.014f), 0.025f, paint, 6);
        }
        for (int end : {-1, 1}) {
            auto screen = [&](float u, float v) {
                auto p = glass(end == 1 ? 1.0f : 0.0f, v);
                p.x() += end * 0.065f * std::sin(v * TAU / 2) * (1 - u * u);
                p.z() += (0.046f + 0.017f * std::sin(v * TAU / 2)) * (1 - u * u);
                p.y() *= u;
                return p;
            };
            panel(20, 16, screen, [&](float u, float v) {
                return rgb(0x81949e, 0.40f + 0.56f * v - 0.12f * u * u + 0.10f * std::tanh(19 * (v - 0.51f - 0.23f * u * u)));
            });
            panel(16, 10, [&](float u, float v) {
                auto start = screen(u, 0);
                auto finish = face(end, s * u, 1);
                auto p = start * (1 - v) + finish * v;
                p.z() += 0.043f * std::sin(v * TAU / 2) * (1 - u * u);
                return p;
            }, [&](float u, float v) { return rgb(paint, 1.02f + 0.08f * u - 0.18f * v * v); });
        }
        auto top = [&](float u, float v) {
            auto p = rail(blend(header, 0.32f, v));
            p.z() += 0.046f * (1 - u * u);
            p.y() *= u;
            return p;
        };
        panel(14, 20, top, [&](float u, float v) { return rgb(paint, 0.94f + 0.13f * std::sin(v * TAU / 2) + 0.055f * u); });
        if (patrol) {
            box(Point(-0.45f, 0.0f, roof + 0.075f), 0.22f, 1.08f, 0.09f, 0x202426);
            box(Point(-0.45f, -0.34f, roof + 0.08f), 0.23f, 0.36f, 0.095f, 0x2468d6);
            box(Point(-0.45f, 0.34f, roof + 0.08f), 0.23f, 0.36f, 0.095f, 0xf29f16);
        }
        if (hazardLights) {
            box(Point(-0.45f, 0.0f, roof + 0.065f), 0.18f, 0.72f, 0.08f, 0xffaa18);
        }
    }

    Point face(int end, float u, float v) const
    {
        float z = blend(0.18f, belt(end * 2.10f), v);
        float crown = 1 - u * u;
        float reach = 0.15f - 0.082f * std::pow((v - 0.36f) / 0.67f, 2);
        return Point(end * (2.10f + reach * (1 - u * u * u * u * u * u)), u * flank(end * 2.10f, z), z + 0.043f * crown * v);
    }

    void bumper(int end)
    {
        bool front = end == 1;
        panel(36, 18, [&](float u, float v) { return face(end, 2 * u - 1, v); },
              [&](float u, float v) { return rgb(v < 0.115f ? TRIM : paint, 0.54f + 0.34f * v + 0.12f * std::sin(v * 13) + 0.08f * std::cos(2 * u * TAU)); });
        auto band = [&](float left, float right, float bottom, float top, float slope, float offset, int tint) {
            panel(16, 2, [&](float u, float v) {
                float y = blend(left, right, u);
                return face(end, y, blend(bottom, top, v) + slope * std::abs(y)) + X * (end * offset);
            }, [&](float u, float v) { return rgb(tint, 0.7f + 0.34f * v + 0.09f * std::sin(17 * u)); });
        };
        if (front) {
            band(-0.74f, 0.74f, 0.13f, 0.39f, 0, 0.003f, 0x15191b);
            band(-0.54f, 0.54f, 0.46f, 0.76f, 0, 0.003f, TRIM);
        }
        for (int s : {-1, 1}) {
            float slope = front ? 0.197f : 0.105f;
            band(s * 0.48f, s * 1.0f, 0.55f, 0.708f, slope, 0.009f, front ? 0x9ea8ad : 0xae2120);
            band(s * 0.51f, s * 0.94f, 0.62f, 0.66f, slope, 0.012f, front ? 0xf2f2eb : 0xe94236);
        }
    }

    void buildGeometry()
    {
        for (int s : {-1, 1}) {
            side(s);
            cabin(s);
            bumper(s);
        }
        box(UP * 0.225f, 4.14f, 1.45f, 0.086f, TRIM);
        for (int end : {-1, 1}) {
            float reach = 0;
            for (const auto& p : *solid.positions)
                reach = std::max(reach, end * p.x());
            for (auto& p : *solid.positions)
                if (end * p.x() > 2.10f)
                    p.x() = end * (2.10f + 0.15f * (end * p.x() - 2.10f) / (reach - 2.10f));
        }
        auto bounds = osg::BoundingBox();
        for (const auto& p : *solid.positions)
            bounds.expandBy(p);
        if (std::abs(bounds.xMax() - 2.25f) > 1e-4 || std::abs(bounds.xMin() + 2.25f) > 1e-4 || std::abs(bounds.zMin()) > 1e-4)
            throw std::runtime_error("Vehicle envelope alignment error");
        shade(UP * 0.024f, X * 3.18f, Y * 1.52f, 0x111314, 0.92f);
    }

    void build(const char *file)
    {
        buildGeometry();
        save(file);
    }
};

struct HighwayScene : Model {
    std::mt19937 random{91};
    std::ofstream environment;
    int objectId = 0;
    std::array<osg::ref_ptr<osg::Geode>, 5> trees;

    float sample() { return random() / 4294967296.0f; }

    static std::string xyz(Point p)
    {
        std::ostringstream out;
        out << p.x() << " " << p.y() << " " << p.z();
        return out.str();
    }

    void volume(const char *name, Point center, const std::string& shape, const char *material, float heading = 0.0f)
    {
        ++objectId;
        environment << "    <object id=\"" << objectId << "\" name=\"" << name << "-" << objectId
                    << "\" position=\"center " << xyz(center) << "\" shape=\""
                    << shape << "\" orientation=\"" << heading << " 0 0\" material=\"" << material << "\"/>\n";
    }

    void obstacle(const char *name, Point center, Point size, const char *material, float heading = 0.0f)
    {
        volume(name, center, "cuboid " + xyz(size), material, heading);
    }

    void skyAndValley()
    {
        Point sc(350.0f, 0.0f, 0.0f);
        // Bright sunlit European afternoon sky dome
        for (int i = 0; i < 96; i++) {
            auto a = sc + radial(i * TAU / 96) * 1150.0f;
            auto b = sc + radial((i + 1) * TAU / 96) * 1150.0f;
            solid.quad(a - UP * 20, b - UP * 20, b + UP * 240, a + UP * 240, rgb(0xfff6e5), rgb(0x8bc1e8));
            solid.triangle(a + UP * 240, b + UP * 240, sc + UP * 720, rgb(0x8bc1e8), rgb(0x8bc1e8), rgb(0x3b7ac4));
        }
        // Subtle distant green foothills along the horizon (low enough to reveal the blue sky)
        for (int i = 0; i < 72; i++) {
            double t0 = i * TAU / 72, t1 = (i + 1) * TAU / 72;
            float h0 = 4.0f + 7.0f * std::sin(3 * t0 + 0.4) + 3.5f * std::cos(7 * t0);
            float h1 = 4.0f + 7.0f * std::sin(3 * t1 + 0.4) + 3.5f * std::cos(7 * t1);
            auto a = sc + radial(t0) * 980.0f;
            auto b = sc + radial(t1) * 980.0f;
            solid.quad(a - UP * 8, b - UP * 8, b + UP * h1, a + UP * h0, rgb(0x739c64), rgb(0x98b99e));
        }
        // Vibrant sunlit meadow valley floor strictly below z = 0
        box(Point(350.0f, 0.0f, -0.58f), 1900.0f, 1600.0f, 1.0f, 0x84aa56, &surfaces);
        obstacle("ground", Point(350.0f, 0.0f, -0.50f), Point(1900.0f, 1600.0f, 1.0f), "concrete");
    }

    void roadwayInfrastructure()
    {
        box(Point(350.0f, 0.0f, -0.02f), 710.0f, 4.46f, 0.044f, 0xbab7ae, &surfaces);
        box(Point(350.0f, 13.75f, -0.015f), 710.0f, 2.0f, 0.022f, 0x5c6064, &surfaces);
        box(Point(350.0f, 14.48f, -0.002f), 710.0f, 0.16f, 0.006f, 0xf6f4eb);
        box(Point(86.0f, -13.75f, -0.015f), 174.0f, 2.0f, 0.022f, 0x5c6064, &surfaces);
        box(Point(86.0f, -14.48f, -0.002f), 174.0f, 0.16f, 0.006f, 0xf6f4eb);
        box(Point(464.0f, -13.75f, -0.015f), 492.0f, 2.0f, 0.022f, 0x5c6064, &surfaces);
        box(Point(464.0f, -14.48f, -0.002f), 492.0f, 0.16f, 0.006f, 0xf6f4eb);

        auto asphalt = rgb(0x525558, 1.0f, 0.30f);
        patina.quad(Point(-5, -16, 0.005f), Point(705, -16, 0.005f), Point(705, 16, 0.005f), Point(-5, 16, 0.005f), asphalt, asphalt);

        // Central concrete Jersey barrier
        box(Point(350.0f, 0.0f, 0.16f), 700.0f, 0.62f, 0.32f, 0xc7c4ba, &surfaces);
        box(Point(350.0f, 0.0f, 0.56f), 700.0f, 0.28f, 0.54f, 0xd8d5cb, &surfaces);
        obstacle("median-barrier", Point(350.0f, 0.0f, 0.42f), Point(700.0f, 0.50f, 0.84f), "concrete");
        Color dark(0.08f, 0.09f, 0.09f, 0.24f), clear(0, 0, 0, 0);
        soft.quad(Point(0, 0.32f, 0.012f), Point(700, 0.32f, 0.012f), Point(700, 1.05f, 0.012f), Point(0, 1.05f, 0.012f), dark, clear);
        soft.quad(Point(0, -0.32f, 0.012f), Point(700, -0.32f, 0.012f), Point(700, -1.05f, 0.012f), Point(0, -1.05f, 0.012f), dark, clear);

        // Steel W-beam Armco guardrails
        auto guardrail = [&](float x0, float x1, float y) {
            box(Point((x0 + x1) / 2, y, 0.62f), x1 - x0, 0.12f, 0.28f, 0xc0c6cc);
            for (float x = x0; x <= x1; x += 6.0f)
                box(Point(x, y, 0.38f), 0.10f, 0.10f, 0.76f, 0x6f767b);
        };
        guardrail(5.0f, 695.0f, 14.95f);
        guardrail(5.0f, 165.0f, -14.95f);
        guardrail(224.0f, 695.0f, -14.95f);

        // Motorway lighting masts along median
        for (float x = 35.0f; x <= 685.0f; x += 50.0f) {
            if (std::abs(x - 340.0f) < 15.0f)
                continue;
            rod(Point(x, 0.0f, 0.82f), Point(x, 0.0f, 8.2f), 0.09f, 0x80878c, 8);
            for (int s : {-1, 1}) {
                rod(Point(x, 0.0f, 8.15f), Point(x, s * 2.2f, 8.65f), 0.05f, 0x80878c, 6);
                box(Point(x, s * 2.3f, 8.65f), 0.34f, 0.72f, 0.11f, 0xe8ecee);
            }
        }
    }

    void overpassBridge()
    {
        const float cx = 340.0f;
        const float deckW = 12.0f;
        const float deckSpan = 72.0f;
        const float deckBot = 5.45f;
        const float deckTop = 6.55f;

        // Concrete bridge deck & asphalt surface spanning cleanly beyond both verges
        box(Point(cx, 0.0f, (deckBot + deckTop) / 2), deckW, deckSpan, deckTop - deckBot, 0xdad4c8, &surfaces);
        box(Point(cx, 0.0f, deckTop + 0.06f), deckW - 1.2f, deckSpan, 0.12f, 0x525659, &surfaces);
        // Parapets and steel pedestrian railings
        for (int s : {-1, 1}) {
            float px = cx + s * (deckW / 2 - 0.35f);
            box(Point(px, 0.0f, deckTop + 0.42f), 0.45f, deckSpan, 0.84f, 0xe6e0d4, &surfaces);
            box(Point(px, 0.0f, deckTop + 1.25f), 0.08f, deckSpan, 0.08f, 0x767d82);
            for (float y = -34.0f; y <= 34.0f; y += 2.5f)
                box(Point(px, y, deckTop + 1.05f), 0.07f, 0.07f, 0.45f, 0x767d82);
        }
        // Central median pier & sleek tapered outer portal columns (open span, no blocky cubes)
        box(Point(cx, 0.0f, deckBot / 2), 4.6f, 1.15f, deckBot, 0xc7c2b6, &surfaces);
        for (int s : {-1, 1}) {
            box(Point(cx, s * 17.8f, deckBot / 2), 4.4f, 1.25f, deckBot, 0xc7c2b6, &surfaces);
            box(Point(cx, s * 34.0f, deckBot / 2), 6.4f, 2.4f, deckBot, 0xbab5a9, &surfaces);
        }

        obstacle("overpass-deck", Point(cx, 0.0f, (deckBot + deckTop) / 2), Point(deckW, deckSpan, deckTop - deckBot), "concrete");
        obstacle("overpass-pier-center", Point(cx, 0.0f, deckBot / 2), Point(4.6f, 1.15f, deckBot), "concrete");
        obstacle("overpass-pier-south", Point(cx, -17.8f, deckBot / 2), Point(4.4f, 1.25f, deckBot), "concrete");
        obstacle("overpass-pier-north", Point(cx, 17.8f, deckBot / 2), Point(4.4f, 1.25f, deckBot), "concrete");

        // Afternoon cast shadow under the bridge deck
        Color shadow(0.08f, 0.10f, 0.12f, 0.28f);
        soft.quad(Point(cx - 8.5f, -15.5f, 0.011f), Point(cx + 4.5f, -15.5f, 0.011f),
                  Point(cx + 4.5f, 15.5f, 0.011f), Point(cx - 8.5f, 15.5f, 0.011f), shadow, shadow);
    }

    void noiseBarrier(float x0, float x1, float y)
    {
        float len = x1 - x0;
        float cx = (x0 + x1) / 2;
        box(Point(cx, y, 0.60f), len, 0.34f, 1.20f, 0xd1ccc0, &surfaces);
        obstacle("barrier-plinth", Point(cx, y, 0.60f), Point(len, 0.34f, 1.20f), "concrete");
        box(Point(cx, y, 2.45f), len, 0.14f, 2.50f, 0x4f93b8, &surfaces);
        obstacle("barrier-glass", Point(cx, y, 2.45f), Point(len, 0.14f, 2.50f), "glass");
        for (float x = x0; x <= x1; x += 4.0f)
            box(Point(x, y, 1.90f), 0.18f, 0.38f, 3.80f, 0x566066);
    }

    void workZoneAndControlHut()
    {
        // Emergency breakdown bay on eastbound shoulder
        box(Point(542.5f, -13.9f, -0.012f), 46.0f, 3.6f, 0.028f, 0x626567, &surfaces);
        for (int i = 0; i < 8; i++) {
            float x = 516.0f + i * 4.5f;
            float y = -12.3f - (i < 3 ? (2 - i) * 0.45f : 0.0f);
            rod(Point(x, y, 0.0f), Point(x, y, 0.45f), 0.14f, 0xf25c19, 10);
            rod(Point(x, y, 0.45f), Point(x, y, 0.72f), 0.07f, 0xf8f8f2, 10);
        }
        // High-visibility chevron warning trailer board
        box(Point(526.0f, -13.8f, 1.15f), 0.45f, 1.95f, 2.30f, 0x3b4044);
        box(Point(525.7f, -13.8f, 1.75f), 0.08f, 1.75f, 1.05f, 0xf5aa18);
        box(Point(525.6f, -13.8f, 1.75f), 0.06f, 1.10f, 0.60f, 0xdc2e24);

        // Parked disabled hazard vehicle in the emergency breakdown bay (visualizes DENM cause!)
        Car brokenCar(false, 0xbf2c26, false, true);
        brokenCar.buildGeometry();
        auto placed = new osg::MatrixTransform();
        placed->setMatrix(osg::Matrix::translate(543.0f, -13.8f, 0.0f));
        auto geode = new osg::Geode();
        geode->getOrCreateStateSet()->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
        brokenCar.solid.attach(*geode, false);
        brokenCar.soft.attach(*geode, true);
        placed->addChild(geode);
        root->addChild(placed);
        obstacle("breakdown-car", Point(543.0f, -13.8f, 0.75f), Point(4.5f, 1.82f, 1.5f), "aluminium");

        // Highway maintenance control hut
        Point hut(556.0f, -24.5f, 0.0f);
        box(hut + UP * 1.9f, 10.5f, 7.0f, 3.8f, 0xe5d4be, &surfaces);
        box(hut + UP * 4.0f, 11.1f, 7.6f, 0.45f, 0x6e7375, &surfaces);
        box(hut + UP * 1.2f - Y * 3.52f, 2.2f, 0.12f, 2.4f, 0x45535a);
        box(hut + UP * 2.1f + Y * 3.52f, 4.8f, 0.12f, 1.4f, 0x6494ad);
        obstacle("control-hut", hut + UP * 1.9f, Point(10.5f, 7.0f, 3.8f), "brick");
        obstacle("control-hut-roof", hut + UP * 4.0f, Point(11.1f, 7.6f, 0.45f), "concrete");
        shade(hut + UP * 0.03f, X * 7.2f, Y * 5.2f, 0x1a1e20, 0.34f);
    }

    void growTree(Point p, float height)
    {
        rod(p, p + UP * (height * 0.65f), 0.16f, 0x6e5c4a);
        for (int i = 0; i < 12; i++) {
            auto offset = radial(i * 2.39) * (0.60f + sample() * 1.05f);
            auto tip = p + offset + UP * (height - 0.9f + 1.85f * sample());
            rod(p + UP * (height * 0.40f), tip, 0.05f, 0x635343, 5);
            for (int j = 0; j < 340; j++) {
                auto d = radial(sample() * TAU);
                float z = 2 * sample() - 1;
                auto q = tip + d * (1.18f * std::sqrt(1 - z * z)) + UP * (z * 1.32f);
                float light = 0.80f + 0.22f * z + 0.14f * d.y() - 0.10f * d.x() + 0.22f * sample();
                auto u = radial(sample() * TAU) * (0.10f + 0.16f * sample());
                auto v = UP * (0.11f + sample() * 0.16f) + d * 0.19f;
                solid.triangle(q - u, q + u, q + v, rgb(0x4b7032, light), rgb(0x6b9240, light), rgb(0x96b85e, light));
            }
        }
    }

    void plantTree(Point p)
    {
        int kind = random() % trees.size();
        float height = 5.0f + kind * 0.65f;
        obstacle("trunk", p + UP * (height * 0.32f), Point(0.32f, 0.32f, height * 0.65f), "wood");
        volume("crown", p + UP * height, "sphere 2.55", "forest");
        if (!trees[kind]) {
            trees[kind] = new osg::Geode();
            trees[kind]->getOrCreateStateSet()->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
            Mesh crown;
            std::swap(solid, crown);
            growTree(Point(), height);
            std::swap(solid, crown);
            crown.attach(*trees[kind], false);
        }
        auto instance = new osg::MatrixTransform();
        instance->setMatrix(osg::Matrix::rotate(sample() * TAU, UP) * osg::Matrix::translate(p));
        instance->addChild(trees[kind]);
        root->addChild(instance);
        shade(p + UP * 0.02f, X * 2.2f, Y * 2.2f, 0x1b211a, 0.42f);
    }

    void build()
    {
        environment.exceptions(std::ios::failbit | std::ios::badbit);
        environment.open("highway_env.xml");
        environment << "<environment>\n";

        skyAndValley();
        roadwayInfrastructure();
        overpassBridge();
        noiseBarrier(165.0f, 315.0f, 15.8f);
        noiseBarrier(372.0f, 496.0f, 15.8f);
        noiseBarrier(228.0f, 315.0f, -15.8f);
        noiseBarrier(372.0f, 486.0f, -15.8f);
        workZoneAndControlHut();

        const std::vector<Point> treeSites = {
            {48, 22, 0}, {82, 26, 0}, {122, 23, 0}, {158, 25, 0}, {215, 24, 0},
            {265, 26, 0}, {305, 23, 0}, {385, 24, 0}, {430, 26, 0}, {475, 23, 0},
            {528, 25, 0}, {578, 24, 0}, {625, 26, 0}, {668, 22, 0},
            {55, -24, 0}, {95, -21, 0}, {148, -42, 0}, {195, -30, 0},
            {245, -24, 0}, {292, -25, 0}, {395, -24, 0}, {445, -26, 0},
            {495, -24, 0}, {605, -24, 0}, {655, -23, 0}
        };
        for (const auto& site : treeSites)
            plantTree(site);

        environment << "</environment>\n";
        environment.close();
        save("highway_scenery.osgb");
    }
};

static void buildHazardGantry()
{
    Model m;
    const float h = 6.35f;
    for (float y : {-7.6f, 7.5f}) {
        m.rod(Point(0, y, 0), Point(0, y, h), 0.16f, 0x868d92, 12);
        m.box(Point(0, y, 0.25f), 0.72f, 0.72f, 0.50f, 0xb0b2ac);
    }
    for (float z : {h - 0.55f, h + 0.35f}) {
        m.rod(Point(-0.35f, -7.6f, z), Point(-0.35f, 7.5f, z), 0.08f, 0x959ca0, 8);
        m.rod(Point(0.35f, -7.6f, z), Point(0.35f, 7.5f, z), 0.08f, 0x959ca0, 8);
    }
    for (float y = -7.0f; y <= 7.0f; y += 1.4f) {
        m.rod(Point(-0.35f, y, h - 0.55f), Point(0.35f, y, h + 0.35f), 0.045f, 0x82898e, 6);
        m.rod(Point(0.35f, y, h - 0.55f), Point(-0.35f, y, h + 0.35f), 0.045f, 0x82898e, 6);
    }
    m.box(Point(-0.48f, 0.0f, h - 0.10f), 0.28f, 5.2f, 1.45f, 0x202428);
    m.box(Point(-0.63f, 0.0f, h - 0.10f), 0.03f, 4.9f, 1.25f, 0x111316);
    m.solid.triangle(Point(-0.65f, -1.75f, h - 0.52f), Point(-0.65f, -0.75f, h - 0.52f),
                     Point(-0.65f, -1.25f, h + 0.35f), rgb(0xf59f18), rgb(0xf59f18), rgb(0xffc940));
    m.box(Point(-0.65f, 1.15f, h - 0.10f), 0.03f, 0.85f, 0.85f, 0xe8422b);
    m.box(Point(-0.66f, 1.15f, h - 0.10f), 0.03f, 0.62f, 0.62f, 0xf5f4ed);
    m.box(Point(0.0f, 0.0f, 6.15f), 0.48f, 0.42f, 0.48f, 0xd8dce0);
    m.rod(Point(0.0f, 0.0f, 6.39f), Point(0.0f, 0.0f, 6.95f), 0.035f, 0xf0f2f4, 12);
    m.save("highway_gantry.osgb");
}

static void buildRampGantry()
{
    Model m;
    Point head(0, 0, 5.4f), base(2.4f, -2.4f, 0);
    m.rod(base, base + head, 0.10f, 0x80868b, 10);
    m.rod(base + head, head, 0.075f, 0x80868b, 10);
    m.box(head, 0.52f, 0.36f, 0.56f, 0xd5d9dc);
    m.rod(head + UP * 0.28f, head + UP * 0.82f, 0.032f, 0xf2f4f5, 10);
    m.save("ramp_gantry.osgb");
}

int main()
{
    HighwayScene().build();
    buildHazardGantry();
    buildRampGantry();
    Car(false, 0xb8252c).build("crimson.osgb");
    Car(true, 0x265d96).build("cobalt.osgb");
    Car(true, 0xeef2f6, true).build("patrol.osgb");
    return 0;
}
