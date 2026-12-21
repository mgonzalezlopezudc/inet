// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/visualizer/osg/scene/MaritimeOsgVisualizer.h"

#include <omnetpp/osgutil.h>
#include <osg/Camera>
#include <osg/Depth>
#include <osg/LineWidth>
#include <osg/Point>
#include <osg/Program>
#include <osg/ShapeDrawable>

#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#ifdef INET_WITH_SYNTHETICACOUSTICRANGINGEXCHANGE
#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#endif
#include "inet/mobility/contract/IMobility.h"
#include "inet/visualizer/osg/util/OsgScene.h"

#ifdef INET_WITH_PHYSICALLAYERWIRELESSCOMMON
#include "inet/physicallayer/wireless/common/contract/packetlevel/IPropagation.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#endif

namespace inet {
namespace visualizer {

Define_Module(MaritimeOsgVisualizer);

namespace {

using namespace ::osg;

const Vec4 brass(1, 0.53, 0.035, 1);
const Vec4 teal(0.06, 0.88, 0.86, 1);
const Vec4 ivory(0.92, 0.96, 0.97, 1);
const Vec4 hull(0.035, 0.105, 0.17, 1);

void shader(Node *node, const char *vertex, const char *fragment)
{
    auto program = new Program();
    program->addShader(new Shader(Shader::VERTEX, vertex));
    program->addShader(new Shader(Shader::FRAGMENT, fragment));
    node->getOrCreateStateSet()->setAttributeAndModes(program);
}

void transparent(Node *node)
{
    auto state = node->getOrCreateStateSet();
    state->setMode(GL_BLEND, StateAttribute::ON);
    state->setRenderingHint(StateSet::TRANSPARENT_BIN);
    state->setAttributeAndModes(new Depth(Depth::LEQUAL, 0, 1, false));
}

ShapeDrawable *shape(Group *parent, Shape *part, Vec4 color)
{
    auto drawable = new ShapeDrawable(part);
    drawable->setColor(color);
    parent->addChild(drawable);
    return drawable;
}

// Both planes use the same local coordinates, in metres relative to the
// center of the water surface. Concentrate tessellation near the survey.
Geometry *grid(Group *parent, double radius, double z)
{
    constexpr int n = 180;
    auto vertices = new Vec3Array();
    auto indices = new DrawElementsUInt(GL_TRIANGLES);
    auto coordinate = [radius](int i) {
        double t = 2.0 * i / n - 1;
        return radius * t * (0.25 + 0.75 * t * t);
    };
    for (int j = 0; j <= n; j++)
        for (int i = 0; i <= n; i++) {
            vertices->push_back(Vec3(coordinate(i), coordinate(j), z));
            if (i && j) {
                unsigned k = j * (n + 1) + i;
                for (auto index : {k - n - 2, k - n - 1, k, k, k - 1, k - n - 2})
                    indices->push_back(index);
            }
        }
    auto mesh = new Geometry();
    mesh->setVertexArray(vertices);
    mesh->addPrimitiveSet(indices);
    mesh->setInitialBound(BoundingBox(-radius, -radius, z - 10, radius, radius, z + 2));
    parent->addChild(mesh);
    return mesh;
}

// GLSL 1.20 matches the compatibility profile used by Qtenv's OSG viewer.
// The simulation clock drives every animated shader, including on replay.
const char *oceanVertex = R"glsl(
#version 120
uniform float elapsed;
varying vec3 p, eye;
void main() {
    p = gl_Vertex.xyz;
    eye = gl_ModelViewMatrixInverse[3].xyz;
    if (p.z == 0.0)
        p.z += 0.43*sin(dot(p.xy,vec2(.16,.18)) + elapsed*1.5)
             + 0.24*sin(dot(p.xy,vec2(-.28,.11)) - elapsed*1.8);
    else
        p.z -= 2.5 + 1.35*sin(.046*p.x+.02*p.y) + 1.1*cos(.083*p.y);
    gl_Position = gl_ModelViewProjectionMatrix * vec4(p,1.);
}
)glsl";

const char *oceanFragment = R"glsl(
#version 120
uniform float elapsed;
uniform bool floorPlane;
uniform vec4 wake;
uniform float modelScale;
varying vec3 p, eye;
float hash(vec2 v) {
    return fract(sin(dot(mod(v, 987.),vec2(12.9898,78.233)))*43758.5453);
}
float noise(vec2 v) {
    vec2 i = floor(v), f = fract(v);
    f = f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float ripple(vec2 v) {
    float a = noise(v*.22+elapsed*.25);
    return a + .46*noise(v*.69-a+vec2(elapsed*.42,0.)) + .19*noise(v*1.8+elapsed*.7);
}
void main() {
    vec3 ray = normalize(p-eye);
    float d = length(p-eye);
    vec3 sun = normalize(vec3(-.04,1.,.14));
    vec3 deep = vec3(.007,.115,.201);
    vec3 blue = vec3(.01,.46,.59);
    vec3 color;
    if (floorPlane) {
        vec2 q = p.xy*.27;
        float sand = noise(q*.18)*.65 + noise(q*3.)*.25 + .1*noise(q*12.);
        float caustic = pow(1.-abs(sin(q.x+sin(q.y+elapsed*.42)+2.*noise(q*.6))
                            *.55+cos(q.y+noise(q+elapsed*.23))*.45),9.);
        color = vec3(.055,.185,.23) + vec3(.19,.32,.28)*sand + vec3(.14,.36,.33)*caustic;
        color *= .7+.3*sin(p.x*.055+p.y*.037);
        color = mix(color,deep,1.-exp(-d*.0045));
    }
    else {
        vec2 q = p.xy*vec2(.73,1.3);
        float h = ripple(q);
        vec2 slope = vec2(ripple(q+vec2(.21,0.)),ripple(q+vec2(0.,.21)))-h;
        vec3 n = normalize(vec3(slope*1.6+.06*cos(.16*p.x+.18*p.y+elapsed*1.5),1.));
        vec3 r = reflect(ray,n);
        if (eye.z >= 0.) {
            float fresnel = pow(1.-max(0.,dot(-ray,n)),3.);
            float sparkle = max(0.,dot(r,sun));
            color = mix(vec3(.006,.14,.21),vec3(.035,.46,.51),h*.7);
            color = mix(color,vec3(.64,.77,.84),fresnel*.73);
            color += vec3(1.,.59,.23)*(pow(sparkle,24.)*.57+pow(sparkle,330.)*2.7);
            color = mix(color,vec3(.99,.66,.48),smoothstep(250.,1300.,d)*.9);
            if (dot(wake.zw,wake.zw) > .5) {
                vec2 delta = (p.xy-wake.xy)/modelScale;
                float aft = -dot(delta,wake.zw);
                float side = abs(dot(delta,vec2(wake.w,-wake.z)));
                float gap = side - (aft+16.)*.21;
                float foam = exp(-.28*abs(gap)) + .57*exp(-.009*side*side)*smoothstep(19.,24.,aft);
                foam *= smoothstep(-21.,-9.,aft)*(1.-smoothstep(21.,95.,aft));
                color *= .55+.45*smoothstep(4.,12.,length(vec2(side,aft*.28)));
                color = mix(color,vec3(.82,.98,1.),clamp(foam*(h-.32)*1.3,0.,.9));
            }
        }
        else {
            float window = smoothstep(.5,.8,dot(ray,n));
            color = mix(blue*.57,vec3(.49,1.,.95),window);
            color *= .55+.52*h;
            color += vec3(.68,1.,.91)*pow(max(0.,dot(ray,normalize(vec3(-.32,.37,.88)))+slope.y*.27),25.);
            color = mix(color,deep,smoothstep(90.,650.,d));
        }
    }
    if (eye.z < 0.) {
        vec2 shaft = (ray.xy+vec2(.35,-.18)*ray.z)*vec2(19.,1.);
        float light = noise(shaft+elapsed*.09)*.65 + noise(shaft*3.+elapsed*.12)*.35;
        float glow = smoothstep(-.38,.55,ray.z) * (1.-smoothstep(380.,1150.,d));
        color += vec3(.075,.52,.61)*light*light*glow;
        color += vec3(.07,.36,.38)*glow*exp(-4.*pow(abs(ray.x+.38),2.));
    }
    gl_FragColor = vec4(color,1.);
}
)glsl";

Depth *environment(Group *parent, double radius, double depth)
{
    auto sky = shape(parent, new Sphere(Vec3(), radius * 2), ivory);
    sky->getOrCreateStateSet()->setRenderBinDetails(-3, "RenderBin");
    shader(sky, R"glsl(
#version 120
varying vec3 direction;
varying float altitude;
void main() {
    direction = gl_Vertex.xyz - gl_ModelViewMatrixInverse[3].xyz;
    altitude = gl_ModelViewMatrixInverse[3].z;
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
varying vec3 direction;
varying float altitude;
void main() {
    vec3 v = normalize(direction);
    float s = max(dot(v,normalize(vec3(-.04,1.,.14))),0.);
    vec3 c = mix(vec3(1.,.65,.43),vec3(.09,.32,.55),smoothstep(.0,.37,v.z));
    float cloud = sin(71.*v.z+sin(11.*v.x)+.35*sin(41.*v.x+v.z*71.));
    cloud += .55*sin(119.*v.z+cos(23.*v.x))+.33*sin(237.*v.z+4.*sin(18.*v.x));
    c += vec3(.92,.56,.33)*smoothstep(.4,1.8,cloud)*.23*smoothstep(.02,.13,v.z);
    c += vec3(1.,.46,.12)*pow(s,18.)*.56 + vec3(1.,.94,.76)*smoothstep(.9988,.9992,s);
    gl_FragColor = vec4(altitude < 0. ? vec3(.007,.115,.201) : c,1.);
}
)glsl");
    // Suspended particles move slowly with simulation time. A fixed sequence
    // keeps the artwork reproducible without touching any model RNG.
    auto dust = new Geometry();
    auto points = new Vec3Array();
    for (int i = 1; i <= 35000; i++)
        points->push_back(Vec3(520 * (fmod(i * .754877666, 1.) - .5),
                520 * (fmod(i * .569840291, 1.) - .5), -depth * fmod(i * .414213562, 1.)));
    dust->setVertexArray(points);
    dust->addPrimitiveSet(new DrawArrays(GL_POINTS, 0, points->size()));
    dust->getOrCreateStateSet()->setAttributeAndModes(new ::osg::Point(2));
    transparent(dust);
    shader(dust, R"glsl(
#version 120
uniform float elapsed;
void main() {
    vec4 p = gl_Vertex;
    p.xy += vec2(sin(elapsed*.39+p.z),cos(elapsed*.17+p.x));
    vec4 v = gl_ModelViewMatrix*p;
    float opacity = .6*(1.-smoothstep(5.,90.,length(v.xyz)));
    gl_FrontColor = vec4(.53,1.,.94,opacity);
    gl_Position = gl_ProjectionMatrix*v;
}
)glsl", R"glsl(
#version 120
void main() { gl_FragColor = gl_Color; }
)glsl");
    parent->addChild(dust);
    auto planes = new Group();
    parent->addChild(planes);
    shader(planes, oceanVertex, oceanFragment);
    // Draw the water after the background but before contacts. In the
    // overview it contributes color without hiding anything across it.
    auto floor = grid(planes, radius, -depth)->getOrCreateStateSet();
    floor->setRenderBinDetails(-2, "RenderBin");
    floor->addUniform(new Uniform("floorPlane", true));
    auto surface = grid(planes, radius, 0)->getOrCreateStateSet();
    surface->setRenderBinDetails(-1, "RenderBin");
    surface->addUniform(new Uniform("floorPlane", false));
    auto depthTest = new Depth();
    surface->setAttributeAndModes(depthTest);
    return depthTest;
}

// Low, faceted outcrops on the far side of the survey area. All peaks are
// outside the measurement volume and share one draw call.
void ridge(Group *parent, const Coord& extent)
{
    auto rocks = new Geometry();
    rocks->getOrCreateStateSet()->setRenderBinDetails(-2, "RenderBin");
    auto vertices = new Vec3Array();
    auto colors = new Vec4Array();
    double size = std::min({extent.x, extent.y, extent.z * 2}) * .1;
    auto point = [&](int i, int j) {
        double x = i * .12;
        double y = j * .12;
        double height = sin(x * 1.4 + y) + .43 * cos(4 * x - y * 1.7)
                + .21 * sin(11 * x + 5 * y) + .12 * cos(17 * x - 13 * y);
        double envelope = sin(M_PI * j / 50) * cos(M_PI * i / 220);
        return Vec3(extent.x * i / 110., extent.y * .5 + size * y,
                -extent.z - 5 + size * (1.3 + .58 * height) * envelope);
    };
    auto triangle = [&](Vec3 a, Vec3 b, Vec3 c) {
        Vec3 normal = (b - a) ^ (c - a);
        normal.normalize();
        float light = std::max(0.f, normal * Vec3(-.6, -.35, .72));
        for (auto v : {a, b, c}) {
            vertices->push_back(v);
            colors->push_back(Vec4(.015 + .05 * light, .075 + .17 * light, .12 + .2 * light, 1));
        }
    };
    for (int i = -110; i < 110; i++)
        for (int j = 0; j < 50; j++) {
            Vec3 a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1), d = point(i, j + 1);
            triangle(a, b, c);
            triangle(a, c, d);
        }
    rocks->setVertexArray(vertices);
    rocks->setColorArray(colors, Array::BIND_PER_VERTEX);
    rocks->addPrimitiveSet(new DrawArrays(GL_TRIANGLES, 0, vertices->size()));
    shader(rocks, R"glsl(
#version 120
varying float distanceToEye;
void main() {
    distanceToEye = length((gl_ModelViewMatrix*gl_Vertex).xyz);
    gl_FrontColor = gl_Color;
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
varying float distanceToEye;
void main() {
    gl_FragColor = vec4(mix(gl_Color.rgb,vec3(.007,.115,.201),smoothstep(0.,620.,distanceToEye)),1.);
}
)glsl");
    parent->addChild(rocks);
}

void shadeModel(Group *model)
{
    shader(model, R"glsl(
#version 120
varying vec3 normal, position;
void main() {
    normal = gl_NormalMatrix*gl_Normal;
    position = (gl_ModelViewMatrix*gl_Vertex).xyz;
    gl_FrontColor = gl_Color;
    gl_BackColor = gl_Color;
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
varying vec3 normal, position;
void main() {
    vec3 n = normalize(normal);
    vec3 eye = normalize(-position);
    vec3 light = normalize(vec3(-.5,.9,.42));
    float spec = pow(max(dot(n,normalize(light+eye)),0.),36.);
    float rim = pow(1.-abs(dot(n,eye)),3.);
    vec3 c = gl_Color.rgb*(.53+.62*max(0.,dot(n,light))) + vec3(.32,.68,.78)*rim*.55 + spec*.45;
    gl_FragColor = vec4(c,1.);
}
)glsl");
}

void box(Group *parent, Vec3 center, Vec3 size, Vec4 color)
{
    shape(parent, new ::osg::Box(center, size.x(), size.y(), size.z()), color);
}

void drum(Group *parent, Vec3 center, float radius, float height, Vec4 color, bool horizontal = false)
{
    auto cylinder = new Cylinder(center, radius, height);
    if (horizontal)
        cylinder->setRotation(Quat(M_PI_2, Vec3(0, 1, 0)));
    shape(parent, cylinder, color);
}

void vessel(Group *parent)
{
    // Hull stations from the transom to the bow, with a contrasting waterline.
    auto hullMesh = new Geometry();
    auto vertices = new Vec3Array();
    auto colors = new Vec4Array();
    auto normals = new Vec3Array();
    auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec4 color) {
        Vec3 n = (b - a) ^ (d - a);
        n.normalize();
        for (auto v : {a, b, c, d}) {
            vertices->push_back(v);
            colors->push_back(color);
            normals->push_back(n);
        }
    };
    for (int side : {-1, 1}) {
        Vec3 last(-22, 5 * side, 0);
        for (Vec3 current : {Vec3(6, 6 * side, 0), Vec3(16, 4 * side, 0), Vec3(24, 0, 0)}) {
            Vec3 up(0, 0, 3.2);
            Vec3 keel(0, 0, -3);
            quad(last, current, current + up, last + up, hull);
            quad(last, last + keel, current + keel, current, Vec4(.8,.13,.06,1));
            quad(last + keel, Vec3(last.x(), 0, -3), Vec3(current.x(), 0, -3), current + keel, hull);
            quad(last + up, current + up, Vec3(current.x(), 0, 3.2), Vec3(last.x(), 0, 3.2), ivory);
            Vec3 trim(0, side * .04, 2.6);
            quad(last + trim, current + trim, current + trim + Vec3(0,0,.24), last + trim + Vec3(0,0,.24), brass);
            Vec3 rail(0, 0, 4.3);
            quad(last + rail, current + rail, current + rail + Vec3(0,0,.11), last + rail + Vec3(0,0,.11), ivory);
            for (int i = 0; i < 5; i++)
                drum(parent, last + (current-last) * (i*.2) + Vec3(0,0,3.8), .057, 1.2, ivory);
            last = current;
        }
    }
    hullMesh->setVertexArray(vertices);
    hullMesh->setColorArray(colors, Array::BIND_PER_VERTEX);
    hullMesh->setNormalArray(normals, Array::BIND_PER_VERTEX);
    hullMesh->addPrimitiveSet(new DrawArrays(GL_QUADS, 0, vertices->size()));
    parent->addChild(hullMesh);
    box(parent, {-22, 0, 0}, {.2, 10, 6.4}, hull);
    box(parent, {1, 0, 5}, {18, 9, 4}, ivory);
    for (int i = -6; i <= 8; i += 2)
        box(parent, {float(i), 0, 5.5}, {1.35, 9.1, 1.1}, hull);
    for (int i = -12; i <= -10; i += 2)
        box(parent, {float(i), -1, 4.4}, {1.9, 5.6, 2.3}, teal);
    drum(parent, {15, 0, 4}, 1.45, 1.7, brass);
    drum(parent, {15, 0, 5}, 1.7, .3, hull);
    box(parent, {4, 0, 8}, {9, 10, 2.4}, hull);
    box(parent, {4, 0, 9.5}, {10, 11, .65}, ivory);
    for (int i = 0; i < 6; i++)
        box(parent, {float(i*1.6), 0, 8}, {.23, 10.1, 2.4}, ivory);
    for (int side : {-1, 1}) {
        box(parent, {-17, float(side*4), 6}, {.6, .6, 6}, brass);
        box(parent, {3, float(side*4), 11}, {.2, .2, 3}, ivory);
        shape(parent, new Sphere({3, float(side*4), 12.5}, .44), side > 0 ? Vec4(1,.12,.08,1) : teal);
    }
    box(parent, {-17, 0, 9}, {.6, 8, .6}, brass);
    drum(parent, {-17, 0, 6.7}, .11, 4.4, hull);
    shape(parent, new Sphere({-17, 0, 4.5}, .57), brass);
    drum(parent, {3, 0, 13}, .24, 7, ivory);
    box(parent, {3, 0, 15}, {.45, 6, .4}, ivory);
    shape(parent, new Sphere({6, 0, 11}, 1.3), ivory);
}

void submersible(Group *parent)
{
    drum(parent, {}, 1.8, 12, brass, true);
    for (int side : {-1, 1}) {
        shape(parent, new Sphere({float(side*6), 0, 0}, 1.79), brass);
        drum(parent, {float(side*5), 0, 0}, 1.83, .76, hull, true);
        drum(parent, {float(side*4.4), 0, 0}, 1.84, .19, ivory, true);
        drum(parent, {7.3, float(side*.84), .28}, .34, .6, ivory, true);
    }
    drum(parent, {7.6, 0, -.2}, .61, .65, hull, true);
    drum(parent, {7.95, 0, -.2}, .43, .06, teal, true);
    box(parent, {-6.3, 0, 0}, {2, 6.8, .22}, hull);
    box(parent, {-6.3, 0, 0}, {2, .22, 5.2}, hull);
    box(parent, {-.7, 0, 0}, {2.1, 9, .18}, brass);
    drum(parent, {-8, 0, 0}, .85, 1.6, hull, true);
    drum(parent, {-8.6, 0, 0}, .89, .2, teal, true);
    box(parent, {1.5, 0, 1.95}, {2, .8, .65}, hull);
    shape(parent, new Sphere({1.7, 0, 2.34}, .33), teal);
    // Two soft inspection lamps taper into the water ahead of the vehicle.
    auto lights = new Group();
    parent->addChild(lights);
    transparent(lights);
    for (int side : {-1, 1}) {
        auto cone = new Cone({19, float(side*1.1), .28}, 3.4, 16);
        cone->setRotation(Quat(-M_PI_2, Vec3(0, 1, 0)));
        shape(lights, cone, ivory);
    }
    shader(lights, R"glsl(
#version 120
varying float distanceFromLamp;
void main() {
    distanceFromLamp = gl_Vertex.x-7.;
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
varying float distanceFromLamp;
void main() {
    gl_FragColor = vec4(.72,.99,1.,.25*exp(-.20*max(0.,distanceFromLamp)));
}
)glsl");
}

void instrument(Group *parent, bool buoy)
{
    if (buoy) {
        drum(parent, {}, 3, 2.4, brass);
        drum(parent, {0, 0, .6}, 3.1, .34, hull);
        drum(parent, {0, 0, 3}, .84, 5.2, brass);
        drum(parent, {0, 0, 3}, .89, 1, ivory);
        drum(parent, {0, 0, 6}, .14, 3, hull);
        shape(parent, new Sphere({0, 0, 7.6}, .56), teal);
    }
    else {
        for (int i = -1; i <= 1; i++)
            for (int j : {-1, 1})
                drum(parent, {float(i*2), float(j*2), -.6}, .26, 9, ivory);
        box(parent, {0, 0, 2}, {5, 5, 1}, brass);
        drum(parent, {0, 0, 4}, 1.65, 3.5, hull);
        drum(parent, {0, 0, 5.4}, 1.7, .45, teal);
        shape(parent, new Sphere({0, 0, 5.7}, 1.1), ivory);
    }
}

MatrixTransform *waveShell(float centerZ, bool trailing, Uniform *& radiusUniform)
{
    auto shell = new MatrixTransform();
    shape(shell, new Sphere(Vec3(), 1), teal);
    transparent(shell);
    auto state = shell->getOrCreateStateSet();
    state->addUniform(new Uniform("waveCenterZ", centerZ));
    radiusUniform = new Uniform("waveRadius", 1.0f);
    state->addUniform(radiusUniform);
    state->addUniform(new Uniform("waveColor", trailing ? Vec4(.18, .72, .96, 1.) : Vec4(.25, 1., .94, 1.)));
    state->addUniform(new Uniform("waveStrength", trailing ? 0.55f : 1.0f));
    shader(shell, R"glsl(
#version 120
uniform float waveCenterZ, waveRadius;
varying float facing, worldZ;
void main() {
    vec3 v = normalize((gl_ModelViewMatrix*gl_Vertex).xyz);
    facing = dot(normalize(gl_NormalMatrix*gl_Normal),v);
    worldZ = waveCenterZ + waveRadius * gl_Vertex.z;
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
uniform vec4 waveColor;
uniform float waveStrength;
varying float facing, worldZ;
void main() {
    if (worldZ > 0.0)
        discard;
    float rim = smoothstep(-2.4, 0.0, worldZ);
    float fresnel = pow(1. - abs(facing), 5.);
    float a = waveStrength * (.035 + .76 * fresnel + .48 * rim);
    gl_FragColor = vec4(mix(waveColor.rgb, vec3(.84, 1., .98), rim * .55), a);
}
)glsl");
    return shell;
}

MatrixTransform *receptionRing(double radius, Uniform *& tintUniform, Uniform *& alphaUniform)
{
    auto ring = new MatrixTransform();
    transparent(ring);
    auto points = new Vec3Array();
    for (int i = 0; i < 64; i++) {
        double angle = i * 2.0 * M_PI / 64.0;
        points->push_back(Vec3(radius * cos(angle), radius * sin(angle), 0));
    }
    auto addLoop = [&](float width, float gain) {
        auto geom = new Geometry();
        geom->setVertexArray(points);
        geom->addPrimitiveSet(new DrawArrays(GL_LINE_LOOP, 0, points->size()));
        auto st = geom->getOrCreateStateSet();
        st->setAttributeAndModes(new LineWidth(width));
        st->addUniform(new Uniform("gain", gain));
        ring->addChild(geom);
    };
    addLoop(9.0f, 0.30f);
    addLoop(3.2f, 1.0f);
    auto state = ring->getOrCreateStateSet();
    tintUniform = new Uniform("tint", Vec4(.25, 1., .94, 1.));
    alphaUniform = new Uniform("alpha", 1.0f);
    state->addUniform(tintUniform);
    state->addUniform(alphaUniform);
    shader(ring, R"glsl(
#version 120
void main() {
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
uniform vec4 tint;
uniform float alpha, gain;
void main() {
    gl_FragColor = vec4(tint.rgb, alpha * gain);
}
)glsl");
    return ring;
}

std::string shortNodeName(const cModule *module)
{
    if (!module)
        return "?";
    if (const char *dn = module->getDisplayName(); dn && *dn)
        return dn;
    return module->getFullName();
}

std::string truncateLabel(const std::string& text, size_t maxLen)
{
    if (text.size() <= maxLen)
        return text;
    return text.substr(0, maxLen - 3) + "...";
}

constexpr int kAcousticTickerRows = 3;

MatrixTransform *opticalBeamCone(double length, double halfAngleRad, Uniform *& alphaUniform)
{
    auto cone = new MatrixTransform();
    transparent(cone);
    constexpr int slices = 32;
    const double radius = length * std::tan(halfAngleRad);
    auto vertices = new Vec3Array();
    auto texCoords = new Vec2Array();
    // Side surface triangles from apex (0,0,0) to base ring at x = length
    for (int i = 0; i < slices; i++) {
        double a0 = i * 2.0 * M_PI / slices;
        double a1 = (i + 1) * 2.0 * M_PI / slices;
        vertices->push_back(Vec3(0, 0, 0));
        texCoords->push_back(Vec2(0, 0));
        vertices->push_back(Vec3(length, radius * cos(a0), radius * sin(a0)));
        texCoords->push_back(Vec2(1, 0));
        vertices->push_back(Vec3(length, radius * cos(a1), radius * sin(a1)));
        texCoords->push_back(Vec2(1, 0));
    }
    auto geom = new Geometry();
    geom->setVertexArray(vertices);
    geom->setTexCoordArray(0, texCoords);
    geom->addPrimitiveSet(new DrawArrays(GL_TRIANGLES, 0, vertices->size()));
    cone->addChild(geom);

    // Crisp outer rim circle at the beam far end
    auto rimPts = new Vec3Array();
    auto rimUv = new Vec2Array();
    for (int i = 0; i < slices; i++) {
        double a = i * 2.0 * M_PI / slices;
        rimPts->push_back(Vec3(length, radius * cos(a), radius * sin(a)));
        rimUv->push_back(Vec2(0.5f, 1.0f));
    }
    auto rim = new Geometry();
    rim->setVertexArray(rimPts);
    rim->setTexCoordArray(0, rimUv);
    rim->addPrimitiveSet(new DrawArrays(GL_LINE_LOOP, 0, rimPts->size()));
    rim->getOrCreateStateSet()->setAttributeAndModes(new LineWidth(2.2f));
    cone->addChild(rim);

    auto state = cone->getOrCreateStateSet();
    alphaUniform = new Uniform("alpha", 1.0f);
    state->addUniform(alphaUniform);
    shader(cone, R"glsl(
#version 120
varying float axial;
void main() {
    axial = gl_MultiTexCoord0.x;
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
uniform float alpha;
varying float axial;
void main() {
    float fade = (1.0 - 0.72 * axial);
    vec3 col = mix(vec3(.22, 1., .86), vec3(.04, .78, .66), axial);
    gl_FragColor = vec4(col, alpha * fade * 0.42);
}
)glsl");
    return cone;
}

Group *dtnTransferArc(const Vec3& from, const Vec3& to, double lift, Uniform *& alphaUniform)
{
    auto group = new Group();
    transparent(group);
    constexpr int segments = 48;
    auto pts = new Vec3Array();
    for (int i = 0; i <= segments; i++) {
        double t = double(i) / segments;
        Vec3 p = from * (1.0 - t) + to * t;
        p.z() += 4.0 * lift * t * (1.0 - t);
        pts->push_back(p);
    }
    auto addStroke = [&](float width, float gain) {
        auto geom = new Geometry();
        geom->setVertexArray(pts);
        geom->addPrimitiveSet(new DrawArrays(GL_LINE_STRIP, 0, pts->size()));
        auto st = geom->getOrCreateStateSet();
        st->setAttributeAndModes(new LineWidth(width));
        st->addUniform(new Uniform("gain", gain));
        group->addChild(geom);
    };
    addStroke(8.0f, 0.28f);
    addStroke(2.8f, 1.0f);

    // Endpoint markers
    auto caps = new Geometry();
    auto capPts = new Vec3Array();
    capPts->push_back(from);
    capPts->push_back(to);
    caps->setVertexArray(capPts);
    caps->addPrimitiveSet(new DrawArrays(GL_POINTS, 0, capPts->size()));
    auto capState = caps->getOrCreateStateSet();
    capState->setAttributeAndModes(new Point(9.0f));
    capState->addUniform(new Uniform("gain", 1.0f));
    group->addChild(caps);

    auto state = group->getOrCreateStateSet();
    alphaUniform = new Uniform("alpha", 1.0f);
    state->addUniform(alphaUniform);
    shader(group, R"glsl(
#version 120
void main() {
    gl_Position = ftransform();
}
)glsl", R"glsl(
#version 120
uniform float alpha, gain;
void main() {
    gl_FragColor = vec4(1.0, 0.72, 0.14, alpha * gain);
}
)glsl");
    return group;
}

std::vector<osgText::Text *> createMaritimeHud(Group *world, const char *title, bool showLegend, bool showTicker,
        bool hasAcoustic, bool hasOptical, bool hasDtn, bool hasRanging)
{
    auto camera = new Camera();
    camera->setReferenceFrame(Transform::ABSOLUTE_RF);
    camera->setProjectionMatrix(Matrix::ortho2D(0, 1600, 0, 800));
    camera->setViewMatrix(Matrix::identity());
    camera->setRenderOrder(Camera::POST_RENDER);
    camera->setClearMask(0);
    camera->setAllowEventFocus(false);
    auto state = camera->getOrCreateStateSet();
    state->setMode(GL_DEPTH_TEST, StateAttribute::OFF);
    state->setMode(GL_BLEND, StateAttribute::ON);
    float top = (showLegend && showTicker) ? 174.f : (showTicker ? 142.f : 78.f);
    auto panel = new Geometry();
    auto corners = new Vec3Array();
    for (float x : {28.f, 590.f})
        for (float y : {24.f, top})
            corners->push_back(Vec3(x, y, 0));
    auto colors = new Vec4Array();
    colors->push_back(Vec4(.015, .068, .115, .86));
    panel->setVertexArray(corners);
    panel->setColorArray(colors, Array::BIND_OVERALL);
    panel->addPrimitiveSet(new DrawArrays(GL_TRIANGLE_STRIP, 0, 4));
    camera->addChild(panel);
    auto makeText = [&](float x, float y, float size, const char *font, Vec4 color, const char *value) {
        auto label = new osgText::Text();
        label->setFont(font);
        label->setFontResolution(64, 64);
        label->setCharacterSize(size);
        label->setPosition(Vec3(x, y, 0));
        label->setColor(color);
        label->setText(value);
        camera->addChild(label);
        return label;
    };
    auto addSwatch = [&](float x, float y, Vec4 color) {
        auto swatch = new Geometry();
        auto verts = new Vec3Array();
        for (float sx : {x, x + 12.f})
            for (float sy : {y, y + 12.f})
                verts->push_back(Vec3(sx, sy, 0));
        auto sc = new Vec4Array();
        sc->push_back(color);
        swatch->setVertexArray(verts);
        swatch->setColorArray(sc, Array::BIND_OVERALL);
        swatch->addPrimitiveSet(new DrawArrays(GL_TRIANGLE_STRIP, 0, 4));
        camera->addChild(swatch);
    };
    if (showLegend) {
        float legendY = showTicker ? 142.f : 44.f;
        float cursorX = 46.f;
        if (hasAcoustic) {
            Vec4 c(.22f, .88f, .92f, 1.f);
            addSwatch(cursorX, legendY + 1.f, c);
            makeText(cursorX + 18.f, legendY, 14, "DejaVuSans-Bold.ttf", c, "ACOUSTIC");
            cursorX += 136.f;
        }
        if (hasOptical) {
            Vec4 c(.18f, .92f, .72f, 1.f);
            addSwatch(cursorX, legendY + 1.f, c);
            makeText(cursorX + 18.f, legendY, 14, "DejaVuSans-Bold.ttf", c, "OPTICAL");
            cursorX += 124.f;
        }
        if (hasDtn) {
            Vec4 c(.98f, .76f, .24f, 1.f);
            addSwatch(cursorX, legendY + 1.f, c);
            makeText(cursorX + 18.f, legendY, 14, "DejaVuSans-Bold.ttf", c, "DTN CUSTODY");
            cursorX += 156.f;
        }
        if (hasRanging) {
            Vec4 c(.88f, .38f, .92f, 1.f);
            addSwatch(cursorX, legendY + 1.f, c);
            makeText(cursorX + 18.f, legendY, 14, "DejaVuSans-Bold.ttf", c, "RANGING FIX");
        }
    }
    std::vector<osgText::Text *> rows;
    if (showTicker) {
        makeText(46, 112, 16, "DejaVuSans-Bold.ttf", ivory, title);
        for (int i = 0; i < kAcousticTickerRows; i++)
            rows.push_back(makeText(46, 84 - i * 24, 15, "DejaVuSansMono.ttf", Vec4(.82, .95, .97, 1), i == 0 ? "waiting for traffic..." : ""));
    }
    world->addChild(camera);
    return rows;
}

} // namespace

using namespace ::osg;

void MaritimeOsgVisualizer::initialize(int stage)
{
    MaritimeVisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LOCAL)
        return;

#ifndef INET_WITH_SYNTHETICACOUSTICRANGINGEXCHANGE
    if (par("displayRanging").boolValue())
        throw cRuntimeError("displayRanging requires the SyntheticAcousticRangingExchange feature");
#endif
    auto canvas = visualizationTargetModule->getOsgCanvas();
    if (canvas->getScene())
        throw cRuntimeError("MaritimeOsgVisualizer needs a dedicated OSG scene");
    modelScale = par("modelScale");
    double x = par("eyeX"), y = par("eyeY"), z = par("eyeZ");
    if (modelScale <= 0 || (x == 0 && y == 0))
        throw cRuntimeError("Set a positive modelScale and a nonvertical camera offset");
    if (*par("followMobility").stringValue()) {
        auto module = getModuleByPath(par("followMobility"));
        followId = check_and_cast<IMobility *>(module)->getId();
        if (std::none_of(filters, filters + NUM_ROLES, [module](const ModuleFilter& filter) { return filter.matches(module); }))
            throw cRuntimeError("followMobility must match a maritime contact filter");
    }
    auto scene = inet::osg::TopLevelScene::getSimulationScene(visualizationTargetModule);
    world = new MatrixTransform();
    world->setName("Survey");
    scene->addChild(world);
    followEye.set(x, y, z);
    bool overview = par("startWithOverview");
    if (overview) {
        double span = std::max({extent.x, extent.y, 2.5 * extent.z});
        overviewEye.set(-.45 * span, -1.05 * span, .27 * extent.z);
        if (followId != -1) {
            approachTime = par("approachTime");
            if (approachTime <= 0)
                throw cRuntimeError("approachTime must be positive when following from the overview");
        }
    }
    double radius = 5 * std::max({extent.x, extent.y, extent.z, followEye.length(), overviewEye.length()});
    canvas->setZLimits(0.25, 4 * radius);
    canvas->setFieldOfViewAngle(50);
    canvas->setCameraManipulatorType(cOsgCanvas::CAM_TRACKBALL);
    auto eye = overview && followId == -1 ? overviewEye : followEye;
    canvas->setGenericViewpoint(cOsgCanvas::Viewpoint({eye.x(), eye.y(), eye.z()}, {0, 0, 0}, {0, 0, 1}));
    auto state = world->getOrCreateStateSet();
    state->setMode(GL_LIGHTING, StateAttribute::OFF);
    timeUniform = new Uniform("elapsed", 0.0f);
    state->addUniform(timeUniform);
    wakeUniform = new Uniform("wake", Vec4());
    state->addUniform(wakeUniform);
    state->addUniform(new Uniform("modelScale", float(modelScale)));
    surfaceDepth = environment(world, radius, extent.z);
    surfaceDepth->setWriteMask(!overview);
    ridge(world, extent);
    world->setMatrix(Matrix::translate(0, 0, extent.z / 2));
    displayReceptions = par("displayReceptions");
    displayTicker = par("displayTicker");
    receptionPersistence = par("receptionPersistence");
    if (receptionPersistence <= SIMTIME_ZERO)
        throw cRuntimeError("receptionPersistence must be positive");
    opticalBeamHalfAngleRad = par("opticalBeamHalfAngle").doubleValueInUnit("rad");
    opticalBeamLength = par("opticalBeamLength").doubleValueInUnit("m");
    opticalBeamPersistence = par("opticalBeamPersistence");
    displayDtnTransfers = par("displayDtnTransfers");
    dtnTransferPersistence = par("dtnTransferPersistence");
    displayRanging = par("displayRanging");
    rangingPersistence = par("rangingPersistence");
    if (opticalBeamHalfAngleRad <= 0 || opticalBeamHalfAngleRad >= M_PI_2 ||
        opticalBeamLength <= 0 || opticalBeamPersistence <= SIMTIME_ZERO ||
        dtnTransferPersistence <= SIMTIME_ZERO || rangingPersistence <= SIMTIME_ZERO)
        throw cRuntimeError("Invalid optical beam, DTN, or ranging overlay visualization parameters");
    bool needTicker = false;
    if (*par("radioMediumModule").stringValue()) {
#ifdef INET_WITH_PHYSICALLAYERWIRELESSCOMMON
        auto medium = getModuleByPath(par("radioMediumModule"));
        check_and_cast<physicallayer::IRadioMedium *>(medium);
        mediumId = medium->getId();
        medium->subscribe(physicallayer::IRadioMedium::signalAddedSignal, this);
        if (displayReceptions || displayTicker) {
            visualizationSubjectModule->subscribe(receptionStartedSignal, this);
            visualizationSubjectModule->subscribe(receptionEndedSignal, this);
        }
        needTicker = true;
#else
        throw cRuntimeError("Wavefronts require the PhysicalLayerWirelessCommon feature");
#endif
    }
    if (*par("opticalMediumModule").stringValue()) {
#ifdef INET_WITH_PHYSICALLAYERWIRELESSCOMMON
        auto optMedium = getModuleByPath(par("opticalMediumModule"));
        check_and_cast<physicallayer::IRadioMedium *>(optMedium);
        opticalMediumId = optMedium->getId();
        optMedium->subscribe(physicallayer::IRadioMedium::signalAddedSignal, this);
        needTicker = true;
#else
        throw cRuntimeError("Optical beams require the PhysicalLayerWirelessCommon feature");
#endif
    }
    if (displayDtnTransfers) {
        dtnHandoffSig = registerSignal("dtnHandoff");
        dtnAdmittedSig = registerSignal("dtnAdmitted");
        bundleSubmittedSig = registerSignal("bundleSubmitted");
        bundleReceivedSig = registerSignal("bundleReceived");
        visualizationSubjectModule->subscribe(dtnHandoffSig, this);
        visualizationSubjectModule->subscribe(dtnAdmittedSig, this);
        visualizationSubjectModule->subscribe(bundleSubmittedSig, this);
        visualizationSubjectModule->subscribe(bundleReceivedSig, this);
        needTicker = true;
    }
    if (displayRanging) {
        positionEstimateChangedSig = registerSignal("positionEstimateChanged");
        visualizationSubjectModule->subscribe(positionEstimateChangedSig, this);
        needTicker = true;
    }
    bool showLegend = par("displayLegend");
    if ((displayTicker || showLegend) && needTicker) {
        const char *title = (opticalMediumId != -1 || displayDtnTransfers || displayRanging) ?
            "MARITIME   /   RECENT EVENTS" : "ACOUSTIC   /   RECENT PACKETS";
        tickerTexts = createMaritimeHud(world, title, showLegend, displayTicker,
                mediumId != -1, opticalMediumId != -1, displayDtnTransfers, displayRanging);
    }
}

void MaritimeOsgVisualizer::preDelete(cComponent *root)
{
    if (world) {
#ifdef INET_WITH_PHYSICALLAYERWIRELESSCOMMON
        if (auto medium = getSimulation()->getModule(mediumId))
            medium->unsubscribe(physicallayer::IRadioMedium::signalAddedSignal, this);
        if (auto optMedium = getSimulation()->getModule(opticalMediumId))
            optMedium->unsubscribe(physicallayer::IRadioMedium::signalAddedSignal, this);
        if (mediumId != -1 && (displayReceptions || displayTicker)) {
            if (auto subject = findModuleByPath(par("visualizationSubjectModule"))) {
                subject->unsubscribe(receptionStartedSignal, this);
                subject->unsubscribe(receptionEndedSignal, this);
            }
        }
#endif
        if (displayDtnTransfers) {
            if (auto subject = findModuleByPath(par("visualizationSubjectModule"))) {
                subject->unsubscribe(dtnHandoffSig, this);
                subject->unsubscribe(dtnAdmittedSig, this);
                subject->unsubscribe(bundleSubmittedSig, this);
                subject->unsubscribe(bundleReceivedSig, this);
            }
        }
        if (displayRanging) {
            if (auto subject = findModuleByPath(par("visualizationSubjectModule")))
                subject->unsubscribe(positionEstimateChangedSig, this);
        }
        rangingFixes.clear();
        waves.clear();
        receptions.clear();
        opticalBeams.clear();
        dtnCustodians.clear();
        dtnTransfers.clear();
        tickerTexts.clear();
        if (world->getNumParents())
            world->getParent(0)->removeChild(world);
        world = nullptr;
    }
    MaritimeVisualizerBase::preDelete(root);
}

void MaritimeOsgVisualizer::receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details)
{
#ifdef INET_WITH_PHYSICALLAYERWIRELESSCOMMON
    if (signal == physicallayer::IRadioMedium::signalAddedSignal) {
        Enter_Method_Silent();
        auto transmission = check_and_cast<physicallayer::ITransmission *>(object);
        auto srcMod = dynamic_cast<cModule *>(source);
        Coord start = transmission->getStartPosition() - origin;
        Vec3 localPos(start.x - extent.x / 2, start.y - extent.y / 2, start.z);
        if (srcMod && srcMod->getId() == opticalMediumId) {
            auto q = transmission->getStartOrientation();
            opticalBeams.push_back({transmission->getStartTime(), transmission->getEndTime(),
                localPos, Quat(q.v.x, q.v.y, q.v.z, q.s)});
            if (displayTicker) {
                auto txRadio = dynamic_cast<const cModule *>(transmission->getTransmitterRadio());
                auto txHost = txRadio ? findContainingNode(txRadio) : nullptr;
                auto pkt = transmission->getPacket();
                std::string pktName = pkt ? truncateLabel(pkt->getName(), 18) : "optical";
                int64_t bytes = pkt ? pkt->getByteLength() : 0;
                pushTicker(opp_stringf("%5.1fs OPT %-10s %s (%lld B)",
                    simTime().dbl(), truncateLabel(shortNodeName(txHost), 10).c_str(), pktName.c_str(), (long long)bytes));
            }
            return;
        }
        double speed = transmission->getMedium()->getPropagation()->getPropagationSpeed().get();
        waves.push_back({transmission->getStartTime(), transmission->getEndTime(), speed, localPos});
        if (displayTicker) {
            auto txRadio = dynamic_cast<const cModule *>(transmission->getTransmitterRadio());
            auto txHost = txRadio ? findContainingNode(txRadio) : nullptr;
            auto pkt = transmission->getPacket();
            std::string pktName = pkt ? truncateLabel(pkt->getName(), 20) : "signal";
            int64_t bytes = pkt ? pkt->getByteLength() : 0;
            pushTicker(opp_stringf("%5.1fs TX  %-10s %s (%lld B)",
                simTime().dbl(), truncateLabel(shortNodeName(txHost), 10).c_str(), pktName.c_str(), (long long)bytes));
        }
        return;
    }
    if (mediumId != -1 && (signal == receptionStartedSignal || signal == receptionEndedSignal)) {
        Enter_Method_Silent();
        auto reception = dynamic_cast<physicallayer::IReception *>(object);
        auto srcMod = dynamic_cast<cModule *>(source);
        auto rxHost = srcMod ? findContainingNode(srcMod) : nullptr;
        if (!reception || !rxHost)
            return;
        auto transmission = reception->getTransmission();
        auto txMedium = transmission ? dynamic_cast<const cModule *>(transmission->getMedium()) : nullptr;
        if (!txMedium || txMedium->getId() != mediumId)
            return;
        Coord pos = reception->getStartPosition() - origin;
        Vec3 localPos(pos.x - extent.x / 2, pos.y - extent.y / 2, pos.z);
        if (signal == receptionStartedSignal) {
            if (displayReceptions) {
                auto& halo = receptions[rxHost->getId()];
                halo.start = simTime();
                halo.active = true;
                halo.errored = false;
                halo.center = localPos;
            }
        }
        else {
            auto frame = dynamic_cast<Packet *>(details);
            bool errored = frame && frame->hasBitError();
            if (displayReceptions) {
                auto& halo = receptions[rxHost->getId()];
                halo.end = simTime();
                halo.active = false;
                halo.errored = errored;
                halo.center = localPos;
            }
            if (displayTicker) {
                auto txRadio = dynamic_cast<const cModule *>(transmission->getTransmitterRadio());
                auto txHost = txRadio ? findContainingNode(txRadio) : nullptr;
                std::string pktName = frame ? truncateLabel(frame->getName(), 16) : "signal";
                pushTicker(opp_stringf("%5.1fs %s %-8s<- %-8s %s",
                    simTime().dbl(), errored ? "ERR" : "RX ",
                    truncateLabel(shortNodeName(rxHost), 8).c_str(),
                    truncateLabel(shortNodeName(txHost), 8).c_str(),
                    pktName.c_str()));
            }
        }
        return;
    }
#endif
    if (displayDtnTransfers && (signal == dtnHandoffSig || signal == bundleSubmittedSig || signal == bundleReceivedSig)) {
        Enter_Method_Silent();
        auto srcMod = dynamic_cast<cModule *>(source);
        auto host = srcMod ? findContainingNode(srcMod) : nullptr;
        if (!host)
            return;
        Vec3 pos = hostLocalPosition(host);
        if (signal == dtnHandoffSig) {
            auto& beacon = dtnCustodians[host->getId()];
            beacon.updated = simTime();
            beacon.holding = true;
            beacon.center = pos;
            if (displayTicker)
                pushTicker(opp_stringf("%5.1fs DTN %-10s custody buffered",
                    simTime().dbl(), truncateLabel(shortNodeName(host), 10).c_str()));
        }
        else if (signal == bundleSubmittedSig) {
            lastDtnSenderHostId = host->getId();
            lastDtnSenderPos = pos;
            lastDtnSubmitTime = simTime();
            auto it = dtnCustodians.find(host->getId());
            if (it != dtnCustodians.end()) {
                it->second.holding = false;
                it->second.updated = simTime();
            }
            if (displayTicker)
                pushTicker(opp_stringf("%5.1fs DTN %-10s bundle forwarded",
                    simTime().dbl(), truncateLabel(shortNodeName(host), 10).c_str()));
        }
        else if (signal == bundleReceivedSig) {
            auto& beacon = dtnCustodians[host->getId()];
            beacon.updated = simTime();
            beacon.holding = false;
            beacon.center = pos;
            if (lastDtnSenderHostId != -1 && lastDtnSenderHostId != host->getId() &&
                (simTime() - lastDtnSubmitTime) <= dtnTransferPersistence)
            {
                dtnTransfers.push_back({simTime(), lastDtnSenderHostId, host->getId(), lastDtnSenderPos, pos});
                if (displayTicker) {
                    auto senderHost = getSimulation()->getModule(lastDtnSenderHostId);
                    pushTicker(opp_stringf("%5.1fs XFR %-8s-> %-8s bundle",
                        simTime().dbl(), truncateLabel(shortNodeName(senderHost), 8).c_str(),
                        truncateLabel(shortNodeName(host), 8).c_str()));
                }
            }
        }
        return;
    }
    MaritimeVisualizerBase::receiveSignal(source, signal, object, details);
}

void MaritimeOsgVisualizer::receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details)
{
    if (displayDtnTransfers && signal == dtnAdmittedSig && value > 0) {
        Enter_Method_Silent();
        auto srcMod = dynamic_cast<cModule *>(source);
        auto host = srcMod ? findContainingNode(srcMod) : nullptr;
        if (host) {
            auto& beacon = dtnCustodians[host->getId()];
            beacon.updated = simTime();
            beacon.holding = true;
            beacon.center = hostLocalPosition(host);
        }
        return;
    }
#ifdef INET_WITH_SYNTHETICACOUSTICRANGINGEXCHANGE
    if (displayRanging && signal == positionEstimateChangedSig) {
        Enter_Method_Silent();
        auto estimator = dynamic_cast<const RuntimeRangePositionEstimator *>(source);
        auto host = estimator ? findContainingNode(estimator) : nullptr;
        if (estimator && host) {
            const auto res = estimator->getResult();
            if (res.status == RuntimeRangePositionEstimator::Status::VALID && res.position) {
                const Coord estCoord((*res.position)[0], (*res.position)[1], (*res.position)[2]);
                const Vec3 estLocal = position(estCoord);
                const Vec3 trueLocal = hostLocalPosition(host);
                auto& fix = rangingFixes[host->getId()];
                fix.updated = simTime();
                fix.hostId = host->getId();
                fix.estPos = estLocal;
                fix.truePos = trueLocal;
                if (displayTicker) {
                    const double errM = (estLocal - trueLocal).length();
                    pushTicker(opp_stringf("%5.1fs FIX %-10s err=%.2fm",
                        simTime().dbl(), truncateLabel(shortNodeName(host), 10).c_str(), errM));
                }
            }
        }
        return;
    }
#endif
    cListener::receiveSignal(source, signal, value, details);
}

void MaritimeOsgVisualizer::removeContact(int id)
{
    if (id == followId)
        wakeUniform->set(Vec4());
    auto it = contacts.find(id);
    if (it != contacts.end()) {
        world->removeChild(it->second.group);
        contacts.erase(it);
    }
}

Vec3 MaritimeOsgVisualizer::position(const Coord& sample) const
{
    return Vec3((sample.x - .5) * extent.x, (sample.y - .5) * extent.y, -sample.z * extent.z);
}

Vec3 MaritimeOsgVisualizer::contactPosition(int hostId, const Vec3& fallback) const
{
    if (auto host = getSimulation()->getModule(hostId)) {
        if (auto mob = host->getSubmodule("mobility")) {
            auto it = tracks.find(mob->getId());
            if (it != tracks.end() && !it->second.samples.empty())
                return position(it->second.samples.back());
        }
    }
    return fallback;
}

Vec3 MaritimeOsgVisualizer::hostLocalPosition(const cModule *host) const
{
    if (host) {
        if (auto mob = dynamic_cast<IMobility *>(host->getSubmodule("mobility"))) {
            Coord c = mob->getCurrentPosition() - origin;
            return Vec3(c.x - extent.x / 2, c.y - extent.y / 2, c.z);
        }
    }
    return Vec3();
}

void MaritimeOsgVisualizer::pushTicker(const std::string& line) const
{
    tickerLines.push_front(line);
    while ((int)tickerLines.size() > kAcousticTickerRows)
        tickerLines.pop_back();
    tickerChanged = true;
}

void MaritimeOsgVisualizer::buildModel(Group *model, Role role) const
{
    if (role == VESSEL)
        vessel(model);
    else if (role == VEHICLE)
        submersible(model);
    else
        instrument(model, role == BUOY);
}

void MaritimeOsgVisualizer::updateLabel(osgText::Text *label, cModule *module, Role role, const Vec3& p) const
{
    double height = role == VESSEL ? 19 : role == VEHICLE ? 6 : 10;
    label->setPosition(p + Vec3(0, 0, height * modelScale));
    label->setText(opp_stringf("%s   %.0f m", getContactName(module), fabs(p.z())));
}

void MaritimeOsgVisualizer::createContact(Contact& contact, cModule *module, Role role) const
{
    contact.group = new cObjectOsgNode(module);
    contact.group->setName(module->getFullPath());
    world->addChild(contact.group);
    contact.pose = new MatrixTransform();
    contact.group->addChild(contact.pose);
    shadeModel(contact.pose);
    buildModel(contact.pose, role);

    if (par("displayLabels").boolValue()) {
        contact.label = new osgText::Text();
        contact.label->setCharacterSizeMode(osgText::TextBase::SCREEN_COORDS);
        contact.label->setCharacterSize(24);
        contact.label->setFont("DejaVuSans.ttf");
        contact.label->setFontResolution(48, 48);
        contact.label->setAxisAlignment(osgText::TextBase::SCREEN);
        contact.label->setAlignment(osgText::TextBase::CENTER_BOTTOM);
        contact.label->setBackdropType(osgText::Text::OUTLINE);
        contact.label->setBackdropColor(hull);
        contact.group->addChild(contact.label);
    }
    contact.trail = new Geometry();
    contact.trail->setUseDisplayList(false);
    contact.trail->setDataVariance(Object::DYNAMIC);
    auto colors = new Vec4Array();
    colors->push_back(role == VEHICLE ? brass : teal);
    contact.trail->setColorArray(colors, Array::BIND_OVERALL);
    contact.trail->getOrCreateStateSet()->setAttributeAndModes(new LineWidth(2));
    contact.trail->addPrimitiveSet(new DrawArrays(GL_LINE_STRIP, 0, 0));
    contact.group->addChild(contact.trail);
}

void MaritimeOsgVisualizer::updateWaves() const
{
    double maxRadius = extent.length();
    for (auto it = waves.begin(); it != waves.end(); ) {
        double leadR = (simTime() - it->start).dbl() * it->speed;
        double trailR = (simTime() - it->end).dbl() * it->speed;
        if (trailR > maxRadius || it->speed <= 0) {
            if (it->shell)
                world->removeChild(it->shell);
            if (it->trailShell)
                world->removeChild(it->trailShell);
            it = waves.erase(it);
        }
        else {
            if (leadR > 0 && leadR <= maxRadius) {
                if (!it->shell) {
                    it->shell = waveShell(it->center.z(), false, it->leadRadius);
                    world->addChild(it->shell);
                }
                it->leadRadius->set(float(leadR));
                it->shell->setMatrix(Matrix::scale(leadR, leadR, leadR) * Matrix::translate(it->center));
            }
            else if (it->shell) {
                world->removeChild(it->shell);
                it->shell = nullptr;
                it->leadRadius = nullptr;
            }
            if (trailR > 0 && trailR <= maxRadius) {
                if (!it->trailShell) {
                    it->trailShell = waveShell(it->center.z(), true, it->trailRadius);
                    world->addChild(it->trailShell);
                }
                it->trailRadius->set(float(trailR));
                it->trailShell->setMatrix(Matrix::scale(trailR, trailR, trailR) * Matrix::translate(it->center));
            }
            ++it;
        }
    }
}

void MaritimeOsgVisualizer::updateReceptions() const
{
    for (auto it = receptions.begin(); it != receptions.end(); ) {
        auto& halo = it->second;
        if (!halo.active && (simTime() - halo.end) >= receptionPersistence) {
            if (halo.ring)
                world->removeChild(halo.ring);
            it = receptions.erase(it);
            continue;
        }
        if (!halo.ring) {
            halo.ring = receptionRing(14.0 * modelScale, halo.tint, halo.alpha);
            world->addChild(halo.ring);
        }
        Vec3 p = contactPosition(it->first, halo.center);
        double scale = 1.0;
        if (halo.active) {
            double phase = 0.5 + 0.5 * sin((simTime() - halo.start).dbl() * 10.0);
            scale = 0.92 + 0.22 * phase;
            halo.tint->set(Vec4(.25, 1., .94, 1.));
            halo.alpha->set(float(0.65 + 0.35 * phase));
        }
        else {
            double age = (simTime() - halo.end) / receptionPersistence;
            scale = 1.0 + 0.35 * age;
            halo.tint->set(halo.errored ? Vec4(1., .26, .22, 1.) : Vec4(.18, .96, .48, 1.));
            halo.alpha->set(float(1.0 - age * age));
        }
        halo.ring->setMatrix(Matrix::scale(scale, scale, 1.0) * Matrix::translate(p + Vec3(0, 0, 1.5)));
        ++it;
    }
}

void MaritimeOsgVisualizer::updateOpticalBeams() const
{
    for (auto it = opticalBeams.begin(); it != opticalBeams.end(); ) {
        double age = (simTime() - it->end).dbl();
        if (age >= opticalBeamPersistence.dbl()) {
            if (it->cone)
                world->removeChild(it->cone);
            it = opticalBeams.erase(it);
            continue;
        }
        if (!it->cone) {
            it->cone = opticalBeamCone(opticalBeamLength, opticalBeamHalfAngleRad, it->alpha);
            world->addChild(it->cone);
        }
        double fade = age <= 0 ? 1.0 : std::max(0.0, 1.0 - age / opticalBeamPersistence.dbl());
        it->alpha->set(float(fade * fade));
        it->cone->setMatrix(Matrix::rotate(it->orientation) * Matrix::translate(it->center));
        ++it;
    }
}

void MaritimeOsgVisualizer::updateDtnOverlays() const
{
    for (auto it = dtnCustodians.begin(); it != dtnCustodians.end(); ) {
        auto& beacon = it->second;
        double age = (simTime() - beacon.updated).dbl();
        if (!beacon.holding && age >= dtnTransferPersistence.dbl()) {
            if (beacon.ring)
                world->removeChild(beacon.ring);
            it = dtnCustodians.erase(it);
            continue;
        }
        if (!beacon.ring) {
            beacon.ring = receptionRing(18.0 * modelScale, beacon.tint, beacon.alpha);
            world->addChild(beacon.ring);
        }
        Vec3 p = contactPosition(it->first, beacon.center);
        double scale = 1.0;
        if (beacon.holding) {
            double pulse = 0.5 + 0.5 * sin(age * 4.5);
            scale = 0.90 + 0.25 * pulse;
            beacon.tint->set(Vec4(1.0, 0.74, 0.16, 1.0));
            beacon.alpha->set(float(0.55 + 0.40 * pulse));
        }
        else {
            double norm = std::min(1.0, age / dtnTransferPersistence.dbl());
            scale = 1.0 + 0.4 * norm;
            beacon.tint->set(Vec4(1.0, 0.84, 0.30, 1.0));
            beacon.alpha->set(float(1.0 - norm * norm));
        }
        beacon.ring->setMatrix(Matrix::scale(scale, scale, 1.0) * Matrix::translate(p + Vec3(0, 0, 3.0)));
        ++it;
    }
    for (auto it = dtnTransfers.begin(); it != dtnTransfers.end(); ) {
        double age = (simTime() - it->start).dbl();
        if (age >= dtnTransferPersistence.dbl()) {
            if (it->arc)
                world->removeChild(it->arc);
            it = dtnTransfers.erase(it);
            continue;
        }
        if (!it->arc) {
            Vec3 from = contactPosition(it->fromHostId, it->fromFallback);
            Vec3 to = contactPosition(it->toHostId, it->toFallback);
            double lift = std::max(18.0, 0.22 * (to - from).length());
            it->arc = dtnTransferArc(from, to, lift, it->alpha);
            world->addChild(it->arc);
        }
        double norm = std::max(0.0, age / dtnTransferPersistence.dbl());
        it->alpha->set(float(1.0 - norm * norm));
        ++it;
    }
}

void MaritimeOsgVisualizer::updateRangingOverlays() const
{
    if (!displayRanging)
        return;
    for (auto it = rangingFixes.begin(); it != rangingFixes.end(); ) {
        auto& fix = it->second;
        double age = (simTime() - fix.updated).dbl();
        if (age >= rangingPersistence.dbl()) {
            if (fix.marker)
                world->removeChild(fix.marker);
            if (fix.errorLine)
                world->removeChild(fix.errorLine);
            it = rangingFixes.erase(it);
            continue;
        }
        Vec3 trueNow = contactPosition(fix.hostId, fix.truePos);
        if (!fix.marker) {
            Uniform *tint = nullptr;
            fix.marker = receptionRing(3.5 * modelScale, tint, fix.alpha);
            tint->set(Vec4(0.88f, 0.38f, 0.92f, 1.0f));
            world->addChild(fix.marker);

            auto line = new Geometry();
            auto verts = new Vec3Array();
            verts->push_back(fix.estPos);
            verts->push_back(trueNow);
            auto colors = new Vec4Array();
            colors->push_back(Vec4(0.88f, 0.38f, 0.92f, 0.9f));
            line->setVertexArray(verts);
            line->setColorArray(colors, Array::BIND_OVERALL);
            line->addPrimitiveSet(new DrawArrays(GL_LINES, 0, 2));
            line->getOrCreateStateSet()->setAttributeAndModes(new LineWidth(2.5f));
            line->getOrCreateStateSet()->setMode(GL_BLEND, StateAttribute::ON);
            fix.errorLine = line;
            world->addChild(line);
        }
        else if (fix.errorLine) {
            auto verts = static_cast<Vec3Array *>(fix.errorLine->getVertexArray());
            (*verts)[0] = fix.estPos;
            (*verts)[1] = trueNow;
            verts->dirty();
            fix.errorLine->dirtyBound();
        }
        double norm = std::max(0.0, std::min(1.0, age / rangingPersistence.dbl()));
        double scale = 0.8 + 0.35 * norm;
        fix.alpha->set(float(1.0 - norm * norm));
        fix.marker->setMatrix(Matrix::scale(scale, scale, 1.0) * Matrix::translate(fix.estPos));
        ++it;
    }
}

void MaritimeOsgVisualizer::updateView() const
{
    auto it = tracks.find(followId);
    if (it == tracks.end() || it->second.samples.empty())
        return;
    Vec3d target = position(it->second.samples.back());
    if (simTime().dbl() >= approachTime) {
        surfaceDepth->setWriteMask(true);
        world->setMatrix(Matrix::translate(-target));
        return;
    }

    // Keep Qtenv's trackball usable throughout the approach. Transform
    // the scene relative to its final home view, leaving user input intact.
    double t = simTime().dbl() / approachTime;
    double blend = t * t * (3 - 2 * t);
    Vec3d center = Vec3d(0, 0, -extent.z / 2) * (1 - blend) + target * blend;
    Vec3d offset = overviewEye * (1 - blend) + followEye * blend;
    Vec3d up(0, 0, 1);
    Matrix home = Matrix::lookAt(followEye, Vec3d(), up);
    world->setMatrix(Matrix::lookAt(center + offset, center, up) * Matrix::inverse(home));
}

void MaritimeOsgVisualizer::refreshDisplay() const
{
    if (!world)
        return;
    timeUniform->set(float(simTime().dbl()));
    updateView();
    updateWaves();
    updateReceptions();
    updateOpticalBeams();
    updateDtnOverlays();
    updateRangingOverlays();
    if (tickerChanged && !tickerTexts.empty()) {
        for (size_t i = 0; i < tickerTexts.size(); i++)
            tickerTexts[i]->setText(i < tickerLines.size() ? tickerLines[i] : "");
        tickerChanged = false;
    }
    for (auto& entry : tracks) {
        auto& track = entry.second;
        if (!track.dirty)
            continue;
        track.dirty = false;
        auto module = getSimulation()->getModule(entry.first);
        if (!module)
            continue;
        auto& contact = contacts[entry.first];
        if (!contact.group)
            createContact(contact, module, track.role);
        contact.group->setNodeMask(track.samples.empty() ? 0 : ~0u);
        if (track.samples.empty()) {
            if (entry.first == followId)
                wakeUniform->set(Vec4());
            continue;
        }
        Vec3 p = position(track.samples.back());
        Quat rotation;
        if (track.samples.size() > 1) {
            Vec3 direction = p - position(track.samples[track.samples.size() - 2]);
            if (direction.normalize() > 0) {
                rotation.makeRotate(Vec3(1, 0, 0), direction);
                if (entry.first == followId && track.role == VESSEL)
                    wakeUniform->set(Vec4(p.x(), p.y(), direction.x(), direction.y()));
            }
        }
        contact.pose->setMatrix(Matrix::scale(modelScale, modelScale, modelScale) * Matrix::rotate(rotation) * Matrix::translate(p));
        if (contact.label)
            updateLabel(contact.label, module, track.role, p);
        auto vertices = new Vec3Array();
        for (auto& sample : track.samples)
            vertices->push_back(position(sample));
        contact.trail->setVertexArray(vertices);
        static_cast<DrawArrays *>(contact.trail->getPrimitiveSet(0))->setCount(vertices->size());
        contact.trail->dirtyBound();
    }
}

} // namespace visualizer
} // namespace inet
