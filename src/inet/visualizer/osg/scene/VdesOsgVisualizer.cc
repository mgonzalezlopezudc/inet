// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/INETDefs.h"

#ifdef INET_WITH_VDES

#include <array>
#include <deque>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <osg/Camera>
#include <osg/Depth>
#include <osg/LineWidth>
#include <osg/Program>
#include <osg/ShapeDrawable>

#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "inet/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "inet/linklayer/vdes/ter/VdeTerMessage_m.h"
#include "inet/linklayer/vdes/ter/VdeTerResourceMessage_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/visualizer/osg/scene/MaritimeOsgVisualizer.h"

namespace inet::visualizer {

namespace {

using namespace ::osg;

const Vec4 slate(.055, .13, .2, 1);
const Vec4 fog(.84, .89, .88, 1);
const Vec4 vermilion(.91, .21, .08, 1);
const Vec4 lantern(1, .84, .39, 1);

void addShape(Group *group, Shape *shape, Vec4 color)
{
    auto drawable = new ShapeDrawable(shape);
    drawable->setColor(color);
    group->addChild(drawable);
}

void block(Group *group, Vec3 p, Vec3 size, Vec4 color)
{
    addShape(group, new ::osg::Box(p, size.x(), size.y(), size.z()), color);
}

void beam(Group *group, Vec3 a, Vec3 b, float radius, Vec4 color)
{
    auto part = new Cylinder((a + b) * .5, radius, (b - a).length());
    Quat rotation;
    rotation.makeRotate(Vec3(0, 0, 1), b - a);
    part->setRotation(rotation);
    addShape(group, part, color);
}

// Local artwork in metres. Only the station mobility sets the antenna position.
void headland(Group *group)
{
    block(group, {45, 28, 0}, {125, 84, 6}, slate);
    block(group, {45, 28, 3}, {126, 85, .8}, {.32, .39, .42, 1});
    for (int i = 0; i < 10; i++)
        block(group, {float(12 * i - 11), -8, 3.5}, {6, .35, .1}, lantern);
    for (int i = 0; i < 10; i++) {
        float x = 12 * i - 12;
        block(group, {x, -14, 1}, {2, 1, 4}, slate);
        block(group, {x, -14, 3}, {2, 1, .7}, lantern);
    }
    for (int i = 0; i < 5; i++)
        addShape(group, new Cylinder({0, 0, float(6 + i * 5)}, 4.8 - i * .4, 5), i % 2 ? vermilion : fog);
    addShape(group, new Cylinder({0, 0, 29}, 5.2, 1.4), slate);
    addShape(group, new Cylinder({0, 0, 31.5}, 2.9, 4), lantern);
    addShape(group, new Cone({0, 0, 34}, 4.3, 3), vermilion);
    for (int i = 0; i < 8; i++) {
        Vec3 foot(3 * cos(i * M_PI / 4), 3 * sin(i * M_PI / 4), 29);
        beam(group, foot, foot + Vec3(0, 0, 5), .18, slate);
    }
    beam(group, {0, 0, 35}, {0, 0, 41}, .2, slate);
    addShape(group, new Sphere({0, 0, 41}, .7), vermilion);
    for (int i = 0; i < 3; i++) {
        float x = 20 + i * 21;
        block(group, {x, 7, 7}, {18, 19, 8}, fog);
        block(group, {x, 7, 11}, {19, 20, 1}, vermilion);
        for (int j = -2; j <= 2; j++)
            block(group, {x + j * 3, -2.6, 8}, {1.8, .2, 2.4}, slate);
    }
    for (int row = 0; row < 3; row++)
        for (int i = 0; i < 5; i++) {
            Vec3 p(18 + i * 14, 24 + row * 6, 5);
            block(group, p, {13, 5, 3}, (row + i) % 2 ? vermilion : slate);
            if ((row + i) % 3)
                block(group, p + Vec3(0, 0, 3), {13, 5, 3}, i % 2 ? fog : Vec4(.06, .48, .54, 1));
        }
    // A dock crane with twin stays and a suspended spreader.
    for (int side : {-1, 1}) {
        beam(group, {float(80 + side * 6), 13, 3}, {80, 13, 28}, 1.2, vermilion);
        beam(group, {80, 13, 39}, {float(80 + side * 18), 13, 28}, .26, slate);
        beam(group, {float(57 + side * 3), 13, 28}, {57, 13, 14}, .16, slate);
    }
    block(group, {80, 13, 32}, {2, 2, 16}, vermilion);
    block(group, {74, 13, 28}, {54, 2, 2}, vermilion);
    block(group, {57, 13, 14}, {7, 2, 1}, lantern);
}

// Layered ridgelines leave a channel of open water under the setting sun.
void coastline(Group *world)
{
    auto mesh = new Geometry();
    auto vertices = new Vec3Array();
    auto colors = new Vec4Array();
    for (int layer = 0; layer < 3; layer++) {
        auto first = vertices->size();
        for (int i = -90; i <= 90; i++) {
            double x = i * 16;
            double y = 1100 - layer * 320 + 35 * sin(i * .21);
            double ridge = .52 + .21 * sin(i * .17 + layer * 2) + .12 * cos(i * .41 + layer) + .05 * sin(i * 1.91);
            double z = (165 - layer * 45) * ridge * std::min(1., std::abs(x + 55) / 360.);
            vertices->push_back(Vec3(x, y, -4));
            vertices->push_back(Vec3(x, y + 100, z));
            colors->push_back(Vec4(.62 - .24 * layer, .47 - .11 * layer, .48 - .09 * layer, 1));
            colors->push_back(Vec4(.76 - .23 * layer, .54 - .10 * layer, .51 - .08 * layer, 1));
        }
        mesh->addPrimitiveSet(new DrawArrays(GL_TRIANGLE_STRIP, first, vertices->size() - first));
    }
    mesh->setVertexArray(vertices);
    mesh->setColorArray(colors, Array::BIND_PER_VERTEX);
    world->addChild(mesh);
    // Quayside silhouettes use deterministic dimensions and no simulation RNG.
    for (int i = 0; i < 52; i++) {
        float x = (i < 26 ? -580 : -200) + i * 14;
        float height = 7 + (i * 17) % 29;
        block(world, {x, 443, 0}, {14, 36, 5}, slate);
        block(world, {x, 445, height / 2}, {13, 20, height}, i % 2 ? slate : Vec4(.22, .29, .36, 1));
        for (int j = 0; j < 3; j++)
            for (float z = height - 3; z > 3; z -= 4)
                block(world, {x + j * 3 - 3, 434, z}, {1.7, .4, 1.5}, lantern);
    }
    for (int i = 0; i < 4; i++) {
        Vec3 hub(-380 + 58 * i, 337 + 8 * i, 58);
        beam(world, hub - Vec3(0, 0, 60), hub, 1.3, fog);
        for (int j = 0; j < 3; j++) {
            double angle = .7 * i + j * 2 * M_PI / 3;
            beam(world, hub, hub + Vec3(23 * cos(angle), 0, 23 * sin(angle)), 1, fog);
        }
    }
}

// In the fleet view each moving hull has its own strip of broken foam.
// The main ocean shader already supplies the wake of a tracked ship.
void wake(Group *model)
{
    auto foam = new Geometry();
    auto vertices = new Vec3Array();
    for (float x : {12.f, -88.f})
        for (float y : {-25.f, 25.f})
            vertices->push_back(Vec3(x, y, .8));
    foam->setVertexArray(vertices);
    foam->addPrimitiveSet(new DrawArrays(GL_TRIANGLE_STRIP, 0, 4));
    auto state = foam->getOrCreateStateSet();
    state->setMode(GL_BLEND, StateAttribute::ON);
    state->setRenderingHint(StateSet::TRANSPARENT_BIN);
    state->setAttributeAndModes(new Depth(Depth::LEQUAL, 0, 1, false));
    auto program = new Program();
    program->addShader(new Shader(Shader::VERTEX, R"glsl(
#version 120
varying vec2 p;
void main() {
    p = gl_Vertex.xy;
    gl_Position = ftransform();
}
)glsl"));
    program->addShader(new Shader(Shader::FRAGMENT, R"glsl(
#version 120
uniform float elapsed;
varying vec2 p;
void main() {
    float aft = 12. - p.x;
    float d = abs(p.y) - 4. - .18*aft;
    float r = aft - 4.*elapsed;
    float flecks = .54 + .23*sin(4.*r+2.*p.y) + .21*sin(2.*r-5.*p.y+sin(r));
    float bow = exp(-.65*abs(d + .55*sin(1.6*r)));
    float wash = smoothstep(31.,36.,aft)*exp(-.027*p.y*p.y);
    float fade = smoothstep(0.,13.,aft)*(1.-smoothstep(27.,98.,aft));
    gl_FragColor = vec4(.79,1.,1.,fade * flecks * (bow + .73*wash));
}
)glsl"));
    state->setAttributeAndModes(program);
    model->addChild(foam);
}

enum Service { AIS, ASM, TER, SAT, NUM_SERVICES };
const char *const services[] = {"AIS", "ASM", "VDE-TER", "VDE-SAT"};
const Vec4 palette[] = {{.07, 1, .94, 1}, {1, .65, .04, 1}, {.94, .33, 1, 1}, {.42, .68, 1, 1}};
const Vec4 errorTint(1.0f, 0.26f, 0.22f, 1.0f);
constexpr int kVdesTickerRows = 3;
constexpr int kArcSegments = 80;

struct VdesTickerEntry {
    std::string text;
    Vec4 color;
};

std::string stationLabel(const cModule *module)
{
    if (!module)
        return "?";
    if (const char *dn = module->getDisplayName(); dn && *dn)
        return dn;
    return module->getFullName();
}

std::string shorten(const std::string& s, size_t maxLen)
{
    if (s.size() <= maxLen)
        return s;
    return s.substr(0, maxLen - 3) + "...";
}

void classifyVdeTer(const Packet *frame, const cModule *receiver, bool errored,
    bool& isControl, bool& isBroadcast, bool& addressed)
{
    isControl = true;
    isBroadcast = true;
    addressed = true;
    if (!frame)
        return;
    std::string_view name = frame->getName();
    if (name.find("data fragment") != std::string_view::npos || name.find("short data") != std::string_view::npos)
        isControl = false;
    if (errored)
        return;
    using namespace inet::vdes::ter;
    const auto messages = decodeVdeTerFrames(*frame);
    if (messages.empty())
        return;
    uint32_t rxStationId = 0;
    bool hasRxId = false;
    if (receiver) {
        if (auto mac = receiver->getSubmodule("terMac")) {
            if (mac->hasPar("stationId")) {
                rxStationId = static_cast<uint32_t>(mac->par("stationId").intValue());
                hasRxId = rxStationId != 0;
            }
        }
    }
    bool sawUnicast = false;
    bool matchedRx = false;
    for (const auto& msg : messages) {
        uint32_t dest = 0;
        if (auto m = dynamicPtrCast<const VdeTerDataFragment>(msg)) {
            isControl = false;
            dest = m->getDestinationId();
        }
        else if (auto m = dynamicPtrCast<const VdeTerShortData>(msg)) {
            isControl = false;
            dest = m->getDestinationId();
        }
        else if (auto m = dynamicPtrCast<const VdeTerAcknowledgment>(msg))
            dest = m->getDestinationId();
        else if (auto m = dynamicPtrCast<const VdeTerResourceRequest>(msg))
            dest = m->getDestinationId();
        else if (auto m = dynamicPtrCast<const VdeTerResourceAllocation>(msg))
            dest = m->getDestinationId();
        if (dest != 0) {
            sawUnicast = true;
            if (hasRxId && dest == rxStationId)
                matchedRx = true;
        }
    }
    if (sawUnicast) {
        isBroadcast = false;
        addressed = !hasRxId || matchedRx;
    }
}

osgText::Text *caption(Group *group, float x, float y, float size, Vec4 color, const char *value)
{
    auto label = new osgText::Text();
    label->setFont("DejaVuSans-Bold.ttf");
    label->setFontResolution(64, 64);
    label->setCharacterSize(size);
    label->setPosition(Vec3(x, y, 0));
    label->setColor(color);
    label->setText(value);
    group->addChild(label);
    return label;
}

// Draw a compact key in screen space, independent of trackball rotations.
Camera *legend(Group *world, float width, float top)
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
    auto panel = new Geometry();
    auto corners = new Vec3Array();
    for (float x : {28.f, 28.f + width})
        for (float y : {27.f, top})
            corners->push_back(Vec3(x, y, 0));
    auto colors = new Vec4Array();
    colors->push_back(Vec4(.015, .068, .115, .89));
    panel->setVertexArray(corners);
    panel->setColorArray(colors, Array::BIND_OVERALL);
    panel->addPrimitiveSet(new DrawArrays(GL_TRIANGLE_STRIP, 0, 4));
    camera->addChild(panel);
    world->addChild(camera);
    return camera;
}

// A luminous core, a translucent outer stroke and a moving highlight.
// Vertex distance is normalized so the pulse duration is independent of range.
Program *makeProgram()
{
    auto program = new Program();
    program->addShader(new Shader(Shader::VERTEX, R"glsl(
#version 120
varying float u;
void main() {
    u = gl_MultiTexCoord0.x;
    gl_Position = ftransform();
}
)glsl"));
    program->addShader(new Shader(Shader::FRAGMENT, R"glsl(
#version 120
uniform float age, opacity;
uniform vec4 tint;
varying float u;
void main() {
    float t = fract(age * 2.0);
    float pulse = exp(-90.0 * (u-t)*(u-t));
    float fade = 1.0 - smoothstep(.60,1.0,age);
    gl_FragColor = vec4(mix(tint.rgb,vec3(1.),pulse*.94),fade*opacity*(.72+.28*pulse));
}
)glsl"));
    return program;
}

Geometry *stroke(Group *group, Vec3Array *points, float width, float opacity)
{
    auto geometry = new Geometry();
    geometry->setUseDisplayList(false);
    geometry->setDataVariance(Object::DYNAMIC);
    auto uv = new Vec2Array();
    for (size_t i = 0; i < points->size(); i++)
        uv->push_back(Vec2(float(i) / (points->size() - 1), 0));
    geometry->setVertexArray(points);
    geometry->setTexCoordArray(0, uv);
    geometry->addPrimitiveSet(new DrawArrays(GL_LINE_STRIP, 0, points->size()));
    auto state = geometry->getOrCreateStateSet();
    state->setAttributeAndModes(new LineWidth(width));
    state->addUniform(new Uniform("opacity", opacity));
    group->addChild(geometry);
    return geometry;
}

Program *makeSolidProgram()
{
    auto program = new Program();
    program->addShader(new Shader(Shader::VERTEX, R"glsl(
#version 120
void main() {
    gl_Position = ftransform();
}
)glsl"));
    program->addShader(new Shader(Shader::FRAGMENT, R"glsl(
#version 120
uniform float age, opacity;
uniform vec4 tint;
void main() {
    float fade = 1.0 - smoothstep(.60, 1.0, age);
    gl_FragColor = vec4(mix(tint.rgb, vec3(1.), .25), fade * opacity);
}
)glsl"));
    return program;
}

} // namespace

/**
 * @ingroup maritime_vdes
 *
 * Displays the radio activity of a coastal VDES fleet. The source ring and
 * the receiver arcs have independent lifetimes. No signal object survives
 * the callback and rendering never asks a mobility model to advance.
 */
class VdesOsgVisualizer : public MaritimeOsgVisualizer
{
  protected:
    struct Event {
        simtime_t start;
        Vec3 from;
        Vec3 to;
        bool errored = false;
        bool overheard = false;
        bool isControl = false;
        ref_ptr<Group> artwork;
        ref_ptr<MatrixTransform> ringXform;
        ref_ptr<MatrixTransform> arrowXform;
        ref_ptr<Vec3Array> points;
        std::array<Geometry *, 3> strokes = {};
        ref_ptr<Uniform> age;
    };

    // Coalesce bursts on each directed path. A self-pair denotes a transmission.
    using Key = std::tuple<Service, int, int>;
    mutable std::map<Key, Event> events;
    ref_ptr<Program> program;
    ref_ptr<Program> solidProgram;
    std::array<int, NUM_SERVICES> transmissions = {};
    std::array<osgText::Text *, NUM_SERVICES> counters = {};
    std::vector<osgText::Text *> vdesTickerRows;
    mutable std::deque<VdesTickerEntry> vdesTicker;
    mutable bool countsChanged = false;
    mutable bool vdesTickerChanged = false;
    bool displayErrors = true;
    bool displayOverheard = true;
    bool showVdesTicker = true;
    simtime_t persistence;
    std::string service;

    virtual void initialize(int stage) override
    {
        MaritimeOsgVisualizer::initialize(stage);
        if (!world || stage != INITSTAGE_LOCAL)
            return;
        persistence = par("persistence");
        if (persistence <= SIMTIME_ZERO)
            throw cRuntimeError("Radio event persistence must be positive");
        service = par("service").stdstringValue();
        displayErrors = par("displayErrors");
        displayOverheard = par("displayOverheard");
        showVdesTicker = par("displayTicker");
        program = makeProgram();
        solidProgram = makeSolidProgram();
        coastline(world);
        bool showLegend = par("displayLegend").boolValue();
        if (showLegend || showVdesTicker) {
            float width = showLegend ? 660.f : 590.f;
            float top = showLegend && showVdesTicker ? 212.f : (showLegend ? 117.f : 138.f);
            auto panel = legend(world, width, top);
            if (showLegend) {
                caption(panel, 48, 86, 16, fog, "VDES   /   TRANSMISSIONS");
                const float offsets[NUM_SERVICES] = {48, 172, 300, 480};
                const float countOffsets[NUM_SERVICES] = {56, 62, 104, 104};
                for (int i = 0; i < NUM_SERVICES; i++) {
                    bool selected = service == "all" || service == services[i];
                    auto color = selected ? palette[i] : Vec4(.55, .62, .68, 1);
                    caption(panel, offsets[i], 49, 18, color, services[i]);
                    counters[i] = caption(panel, offsets[i] + countOffsets[i], 49, 18, color, "0");
                }
            }
            if (showVdesTicker) {
                float baseY = showLegend ? 178.f : 106.f;
                for (int i = 0; i < kVdesTickerRows; i++) {
                    auto row = new osgText::Text();
                    row->setFont("DejaVuSansMono.ttf");
                    row->setFontResolution(64, 64);
                    row->setCharacterSize(15);
                    row->setPosition(Vec3(48, baseY - i * 24, 0));
                    row->setColor(Vec4(.82, .92, .95, 1));
                    row->setText(i == 0 ? "waiting for traffic..." : "");
                    panel->addChild(row);
                    vdesTickerRows.push_back(row);
                }
            }
        }
        visualizationSubjectModule->subscribe(transmissionStartedSignal, this);
        visualizationSubjectModule->subscribe(receptionEndedSignal, this);
    }

    virtual void preDelete(cComponent *root) override
    {
        if (world) {
            if (auto subject = findModuleByPath(par("visualizationSubjectModule"))) {
                subject->unsubscribe(transmissionStartedSignal, this);
                subject->unsubscribe(receptionEndedSignal, this);
            }
            events.clear();
            vdesTickerRows.clear();
        }
        MaritimeOsgVisualizer::preDelete(root);
    }

    virtual void buildModel(Group *model, Role role) const override
    {
        if (role == SENSOR)
            headland(model);
        else {
            MaritimeOsgVisualizer::buildModel(model, role);
            if (role == VESSEL && followId == -1)
                wake(model);
        }
    }

    virtual void updateLabel(osgText::Text *label, cModule *module, Role role, const Vec3& p) const override
    {
        label->setPosition(p + Vec3(0, 0, (role == SENSOR ? 44 : 19) * modelScale));
        label->setCharacterSize(26);
        label->setColor(Vec4(1, .97, .86, 1));
        label->setBackdropOffset(.09);
        label->setText(getContactName(module));
    }

    Vec3 local(const Coord& point) const
    {
        Coord delta = point - origin;
        return Vec3(delta.x - extent.x / 2, delta.y - extent.y / 2, delta.z);
    }

    void pushVdesTicker(const std::string& text, const Vec4& color) const
    {
        vdesTicker.push_front({text, color});
        while ((int)vdesTicker.size() > kVdesTickerRows)
            vdesTicker.pop_back();
        vdesTickerChanged = true;
    }

    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override
    {
        if (signal != transmissionStartedSignal && signal != receptionEndedSignal) {
            MaritimeOsgVisualizer::receiveSignal(source, signal, object, details);
            return;
        }
        Enter_Method_Silent();
        using namespace physicallayer;
        auto reception = dynamic_cast<IReception *>(object);
        auto frame = dynamic_cast<Packet *>(details);
        bool errored = false;
        if (signal == receptionEndedSignal) {
            if (!reception || !frame)
                return;
            errored = frame->hasBitError();
            if (errored && !displayErrors)
                return;
        }
        auto transmission = reception ? reception->getTransmission() : dynamic_cast<ITransmission *>(object);
        if (!transmission)
            return;
        auto radio = dynamic_cast<const cModule *>(transmission->getTransmitterRadio());
        auto port = radio ? radio->getParentModule() : nullptr;
        if (!port)
            return;
        const std::string_view type = port->getNedTypeName();
        Service kind;
        if (type == "inet.physicallayer.wireless.ais.AisRadioPort")
            kind = AIS;
        else if (type == "inet.physicallayer.wireless.vdes.AsmRadioPort")
            kind = ASM;
        else if (type == "inet.physicallayer.wireless.vdes.VdeTerRadioPort")
            kind = TER;
        else if (type == "inet.physicallayer.wireless.vdes.VdeSatRadioPort")
            kind = SAT;
        else
            return;
        if (!reception && counters[kind]) {
            transmissions[kind]++;
            countsChanged = true;
        }
        if (service != "all" && service != services[kind])
            return;
        auto sender = port->getParentModule();
        auto receiverPort = source->getParentModule();
        auto receiver = reception && receiverPort ? receiverPort->getParentModule() : sender;
        if (!sender || !receiver || (reception && receiver == sender))
            return;
        const Packet *pkt = reception ? frame : transmission->getPacket();
        bool isControl = false;
        bool isBroadcast = true;
        bool addressed = true;
        if (kind == TER && pkt)
            classifyVdeTer(pkt, reception ? receiver : nullptr, errored, isControl, isBroadcast, addressed);
        bool overheard = reception && !errored && !isBroadcast && !addressed;
        if (overheard && !displayOverheard)
            return;
        if (showVdesTicker) {
            const char *svc = kind == TER ? "TER" : (kind == SAT ? "SAT" : services[kind]);
            std::string pktName = pkt ? shorten(pkt->getName(), 22) : "";
            if (!reception && isBroadcast) {
                pushVdesTicker(opp_stringf("%5.1fs %-3s %-11s -> all  %s",
                    simTime().dbl(), svc, shorten(stationLabel(sender), 11).c_str(), pktName.c_str()), palette[kind]);
            }
            else if (reception && errored) {
                pushVdesTicker(opp_stringf("%5.1fs %-3s %-11s -> %-11s [ERR]",
                    simTime().dbl(), svc, shorten(stationLabel(sender), 11).c_str(),
                    shorten(stationLabel(receiver), 11).c_str()), errorTint);
            }
            else if (reception && !isBroadcast && addressed) {
                pushVdesTicker(opp_stringf("%5.1fs %-3s %-11s -> %-11s %s",
                    simTime().dbl(), svc, shorten(stationLabel(sender), 11).c_str(),
                    shorten(stationLabel(receiver), 11).c_str(), pktName.c_str()), palette[kind]);
            }
        }
        auto clampOrbit = [&](const Vec3& pt, const Vec3& anchor) -> Vec3 {
            if (kind != SAT)
                return pt;
            Vec3 delta = pt - anchor;
            const double limit = std::max(250.0, 1.8 * extent.length());
            if (delta.length() > limit) {
                delta.normalize();
                return anchor + delta * limit;
            }
            return pt;
        };
        auto& event = events[{kind, sender->getId(), receiver->getId()}];
        event.start = simTime();
        Vec3 rawFrom = local(transmission->getStartPosition());
        Vec3 rawTo = reception ? local(reception->getEndPosition()) : rawFrom;
        event.from = clampOrbit(rawFrom, rawTo);
        event.to = reception ? clampOrbit(rawTo, rawFrom) : event.from;
        event.errored = errored;
        event.overheard = overheard;
        event.isControl = isControl;
        if (event.artwork) {
            world->removeChild(event.artwork);
            event.artwork = nullptr;
            event.ringXform = nullptr;
            event.arrowXform = nullptr;
            event.points = nullptr;
            event.strokes = {};
        }
    }

    Vec3 arcPoint(const Vec3& from, const Vec3& to, Service kind, bool isControl, double t) const
    {
        double crest = kind == SAT ? 85.0 : (kind == TER ? (isControl ? 22 + 6 * kind : 42 + 10 * kind) : (33 + 9 * kind));
        double height = 13 * modelScale + 4 * t * (1 - t) * crest;
        return from * (1 - t) + to * t + Vec3(0, 0, height);
    }

    void updateArcGeometry(Event& event, Service kind) const
    {
        for (int i = 0; i <= kArcSegments; i++)
            (*event.points)[i] = arcPoint(event.from, event.to, kind, event.isControl, double(i) / kArcSegments);
        event.points->dirty();
        for (auto *s : event.strokes) {
            if (s)
                s->dirtyBound();
        }
        if (event.arrowXform) {
            Vec3 mid = arcPoint(event.from, event.to, kind, event.isControl, 0.54);
            Vec3 ahead = arcPoint(event.from, event.to, kind, event.isControl, 0.57);
            Vec3 tangent = ahead - mid;
            Quat rot;
            if (tangent.normalize() > 0)
                rot.makeRotate(Vec3(0, 0, 1), tangent);
            event.arrowXform->setMatrix(Matrix::rotate(rot) * Matrix::translate(mid));
        }
    }

    void drawEvent(Event& event, Service kind, bool transmitting) const
    {
        auto group = new Group();
        event.artwork = group;
        event.age = new Uniform("age", 0.f);
        auto state = group->getOrCreateStateSet();
        state->setAttributeAndModes(program);
        state->setMode(GL_BLEND, StateAttribute::ON);
        state->setRenderingHint(StateSet::TRANSPARENT_BIN);
        state->setAttributeAndModes(new Depth(Depth::LEQUAL, 0, 1, false));
        state->addUniform(event.age);
        state->addUniform(new Uniform("tint", event.errored ? errorTint : palette[kind]));
        event.points = new Vec3Array(kArcSegments + 1);
        float widthScale = 1.0f;
        float opacityScale = 1.0f;
        if (!transmitting) {
            if (kind == TER) {
                widthScale *= event.isControl ? 0.72f : 1.15f;
                opacityScale *= event.isControl ? 0.85f : 1.0f;
            }
            if (event.overheard) {
                widthScale *= 0.65f;
                opacityScale *= 0.28f;
            }
        }
        if (transmitting) {
            event.ringXform = new MatrixTransform();
            event.ringXform->setMatrix(Matrix::translate(event.from));
            for (int i = 0; i <= kArcSegments; i++) {
                double angle = (double(i) / kArcSegments) * 2 * M_PI;
                double radius = (27 + 3 * kind) * modelScale;
                (*event.points)[i] = Vec3(radius * cos(angle), radius * sin(angle), 2);
            }
            event.strokes[0] = stroke(event.ringXform, event.points, 12 * widthScale, .13f * opacityScale);
            event.strokes[1] = stroke(event.ringXform, event.points, 6 * widthScale, .32f * opacityScale);
            event.strokes[2] = stroke(event.ringXform, event.points, 2.5f * widthScale, opacityScale);
            group->addChild(event.ringXform);
        }
        else {
            event.strokes[0] = stroke(group, event.points, 12 * widthScale, .13f * opacityScale);
            event.strokes[1] = stroke(group, event.points, 6 * widthScale, .32f * opacityScale);
            event.strokes[2] = stroke(group, event.points, 2.5f * widthScale, opacityScale);
            event.arrowXform = new MatrixTransform();
            float coneScale = event.overheard ? 0.72f : (kind == TER && event.isControl ? 0.85f : 1.0f);
            auto cone = new Cone(Vec3(), 2.2f * modelScale * coneScale, 7.5f * modelScale * coneScale);
            auto drawable = new ShapeDrawable(cone);
            drawable->setColor(Vec4(1, 1, 1, 1));
            auto arrowState = event.arrowXform->getOrCreateStateSet();
            arrowState->setAttributeAndModes(solidProgram);
            arrowState->addUniform(new Uniform("opacity", 0.92f * opacityScale));
            event.arrowXform->addChild(drawable);
            group->addChild(event.arrowXform);
            updateArcGeometry(event, kind);
        }
        world->addChild(group);
    }

    virtual void refreshDisplay() const override
    {
        MaritimeOsgVisualizer::refreshDisplay();
        if (countsChanged) {
            for (int i = 0; i < NUM_SERVICES; i++)
                counters[i]->setText(std::to_string(transmissions[i]));
            countsChanged = false;
        }
        if (vdesTickerChanged && !vdesTickerRows.empty()) {
            for (size_t i = 0; i < vdesTickerRows.size(); i++) {
                if (i < vdesTicker.size()) {
                    vdesTickerRows[i]->setText(vdesTicker[i].text);
                    vdesTickerRows[i]->setColor(vdesTicker[i].color);
                }
                else
                    vdesTickerRows[i]->setText("");
            }
            vdesTickerChanged = false;
        }
        for (auto it = events.begin(); it != events.end(); ) {
            auto& event = it->second;
            auto [kind, sender, receiver] = it->first;
            double age = (simTime() - event.start) / persistence;
            if (age >= 1) {
                if (event.artwork)
                    world->removeChild(event.artwork);
                it = events.erase(it);
            }
            else {
                bool transmitting = sender == receiver;
                Vec3 curFrom = contactPosition(sender, event.from);
                Vec3 curTo = transmitting ? curFrom : contactPosition(receiver, event.to);
                bool moved = (curFrom - event.from).length2() > 1e-4f || (curTo - event.to).length2() > 1e-4f;
                event.from = curFrom;
                event.to = curTo;
                if (!event.artwork)
                    drawEvent(event, kind, transmitting);
                else if (moved) {
                    if (transmitting && event.ringXform)
                        event.ringXform->setMatrix(Matrix::translate(event.from));
                    else if (!transmitting && event.points)
                        updateArcGeometry(event, kind);
                }
                event.age->set(float(age));
                ++it;
            }
        }
    }
};

Define_Module(VdesOsgVisualizer);

} // namespace inet::visualizer

#endif
