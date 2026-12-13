// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/INETDefs.h"

#ifdef INET_WITH_VDES

#include <array>
#include <string_view>
#include <tuple>

#include <osg/Camera>
#include <osg/Depth>
#include <osg/LineWidth>
#include <osg/Program>
#include <osg/ShapeDrawable>

#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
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

enum Service { AIS, ASM, TER, NUM_SERVICES };
const char *const services[] = {"AIS", "ASM", "VDE-TER"};
const Vec4 palette[] = {{.07, 1, .94, 1}, {1, .65, .04, 1}, {.94, .33, 1, 1}};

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
Camera *legend(Group *world)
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
    for (float x : {28.f, 460.f})
        for (float y : {27.f, 117.f})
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

void stroke(Group *group, Vec3Array *points, float width, float opacity)
{
    auto geometry = new Geometry();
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
        ref_ptr<Group> artwork;
        ref_ptr<Uniform> age;
    };

    // Coalesce bursts on each directed path. A self-pair denotes a transmission.
    using Key = std::tuple<Service, int, int>;
    mutable std::map<Key, Event> events;
    ref_ptr<Program> program;
    std::array<int, NUM_SERVICES> transmissions = {};
    std::array<osgText::Text *, NUM_SERVICES> counters = {};
    mutable bool countsChanged = false;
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
        program = makeProgram();
        coastline(world);
        if (par("displayLegend").boolValue()) {
            auto panel = legend(world);
            caption(panel, 48, 86, 16, fog, "VDES   /   TRANSMISSIONS");
            for (int i = 0; i < NUM_SERVICES; i++) {
                bool selected = service == "all" || service == services[i];
                auto color = selected ? palette[i] : Vec4(.55, .62, .68, 1);
                float x = 48 + 127 * i;
                caption(panel, x, 49, 18, color, services[i]);
                counters[i] = caption(panel, x + (i == TER ? 98 : 60), 49, 18, color, "0");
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
        if (signal == receptionEndedSignal && (!reception || !frame || frame->hasBitError()))
            return;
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
        auto& event = events[{kind, sender->getId(), receiver->getId()}];
        event.start = simTime();
        event.from = local(transmission->getStartPosition());
        event.to = reception ? local(reception->getEndPosition()) : event.from;
        if (event.artwork) {
            world->removeChild(event.artwork);
            event.artwork = nullptr;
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
        state->addUniform(new Uniform("tint", palette[kind]));
        auto points = new Vec3Array();
        for (int i = 0; i <= 80; i++) {
            double t = i / 80.;
            if (transmitting) {
                double angle = t * 2 * M_PI;
                double radius = (27 + 3 * kind) * modelScale;
                points->push_back(event.from + Vec3(radius * cos(angle), radius * sin(angle), 2));
            }
            else {
                double height = 13 * modelScale + 4 * t * (1 - t) * (33 + 9 * kind);
                points->push_back(event.from * (1 - t) + event.to * t + Vec3(0, 0, height));
            }
        }
        stroke(group, points, 12, .13);
        stroke(group, points, 6, .32);
        stroke(group, points, 2.5, 1);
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
                if (!event.artwork)
                    drawEvent(event, kind, sender == receiver);
                event.age->set(float(age));
                ++it;
            }
        }
    }
};

Define_Module(VdesOsgVisualizer);

} // namespace inet::visualizer

#endif
