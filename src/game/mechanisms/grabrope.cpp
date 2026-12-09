#include "grabrope.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tools/sfmlcompat.h"
#include "game/constants.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
// how much a metre of rope weighs. the player is carried by the anchor limit rather than by the chain,
// so this only has to be heavy enough that he cannot fling the rope around.
constexpr auto default_weight_kg_per_m = 0.5f;

// how hard a player sliding down the rope is braked. gravity is 8, so this slides him about twice as far
// as he fell before catching the rope; a normal jump across slides him one to two metres.
constexpr auto default_slide_friction_mps2 = 4.0f;

// how far off the chain the player may be and still grab it
constexpr auto grab_tolerance_px = 8.0f;

// same value the harpoon gives its rope segments
constexpr auto default_chain_link_damping = 0.1f;

static constexpr std::array grab_rope_properties{
   PropertyInfo{.name = "z", .type = "int", .default_value = int32_t{20}},
   PropertyInfo{.name = "damping", .type = "float", .default_value = default_chain_link_damping},
   PropertyInfo{.name = "weight", .type = "float", .default_value = default_weight_kg_per_m},
   PropertyInfo{.name = "slide_friction", .type = "float", .default_value = default_slide_friction_mps2},
};
static constexpr MechanismSchema grab_rope_schema{
   .type_name = "GrabRope",
   .layer_name = "grab_ropes",
   .default_width = 24,
   .default_height = 96,
   .properties = grab_rope_properties,
};
const auto registered_grabrope = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(grab_rope_schema);

   registry.mapGroupToLayer("GrabRope", "grab_ropes");

   // grab ropes are stored in the shared rope group, the same way ropes with light are
   registry.registerLayerName(
      "grab_ropes",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<GrabRope>(parent);
         mechanism->setup(data);
         mechanisms["ropes"]->push_back(mechanism);
      }
   );
   registry.registerObjectGroup(
      "GrabRope",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<GrabRope>(parent);
         mechanism->setup(data);
         mechanisms["ropes"]->push_back(mechanism);
      }
   );
   return true;
}();
}  // namespace

GrabRope::GrabRope(GameNode* parent) : Rope(parent)
{
   setClassName(typeid(GrabRope).name());

   // without damping the slack tail keeps swinging on its own long after the player stopped moving
   _damping = default_chain_link_damping;
}

std::string_view GrabRope::objectName() const
{
   return "GrabRope";
}

void GrabRope::setup(const GameDeserializeData& data)
{
   Rope::setup(data);

   _weight_kg_per_m = ValueReader::readValue<float>("weight", data._tmx_object->_properties->_map).value_or(default_weight_kg_per_m);
   _slide_friction_mps2 =
      ValueReader::readValue<float>("slide_friction", data._tmx_object->_properties->_map).value_or(default_slide_friction_mps2);

   // the chain stays the sensors Rope leaves it as and touches nothing; the player holds on through his
   // own joints. a chain that collided with the level could be dragged through a thin floor by the player
   // hanging on it, and then stayed caught underneath, stretched to several times its length.
   makeChainCarryable();
   limitChainLength(*data._world);
}

void GrabRope::limitChainLength(b2World& world)
{
   // the joints between the links give way under the player's pull and let the chain grow to several
   // times its length. a limit from the suspension point to every link, as long as the rope up to that
   // link, makes that impossible whatever pulls on it; it never pulls a link that is closer. each limit
   // leaves one segment of slack: a limit sitting exactly at the hanging length is touched all the time
   // and fights the links' own joints, which keeps the rope from ever coming to rest.
   const auto anchor_m = getAnchorLocalPosition();

   for (auto* chain_element : _chain_elements)
   {
      b2DistanceJointDef limit_def;
      limit_def.bodyA = getAnchorBody();
      limit_def.bodyB = chain_element;
      limit_def.localAnchorA = anchor_m;
      limit_def.localAnchorB = b2Vec2{0.0f, 0.0f};
      limit_def.length = 0.0f;
      limit_def.minLength = 0.0f;
      limit_def.maxLength = (chain_element->GetPosition() - anchor_m).Length() + _segment_length_m;
      limit_def.stiffness = 0.0f;
      limit_def.damping = 0.0f;
      limit_def.collideConnected = false;
      world.CreateJoint(&limit_def);
   }
}

const std::vector<b2Body*>& GrabRope::getChainElements() const
{
   return _chain_elements;
}

float GrabRope::getSegmentLength() const
{
   return _segment_length_m;
}

void GrabRope::draw(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& states)
{
   if (_drawn_by_holder)
   {
      return;
   }

   Rope::draw(color, normal, states);
}

void GrabRope::drawForHolder(
   sf::RenderTarget& color,
   sf::RenderTarget& normal,
   const sf::RenderStates& states,
   const std::optional<DrawnPoint>& hand
)
{
   if (!hand || (_chain_elements.size() < 2))
   {
      Rope::draw(color, normal, states);
      return;
   }

   auto points = readDrawnChainPoints();
   const auto after_hand =
      std::ranges::find_if(points, [&hand](const DrawnPoint& point) { return point._element_position > hand->_element_position; });
   points.insert(after_hand, hand.value());
   drawStrip(color, normal, states, buildStrip(points));
}

void GrabRope::setDrawnByHolder(bool drawn_by_holder)
{
   _drawn_by_holder = drawn_by_holder;
}

float GrabRope::getSlideFriction() const
{
   return _slide_friction_mps2;
}

b2Vec2 GrabRope::getAnchorLocalPosition() const
{
   const auto position_px = getPixelPosition();
   return b2Vec2{static_cast<float>(position_px.x) * MPP, static_cast<float>(position_px.y) * MPP};
}

bool GrabRope::isWithinGrabRange(const sf::FloatRect& rect_px) const
{
   // one segment at a time: the box around a whole swinging chain covers a lot of empty air
   for (auto element_index = 0u; element_index + 1 < _chain_elements.size(); element_index++)
   {
      const auto from_m = _chain_elements[element_index]->GetPosition();
      const auto to_m = _chain_elements[element_index + 1]->GetPosition();

      // the tolerance is applied to the segment rather than to the player: a segment of a rope hanging
      // straight down has no width at all, and a rect without area intersects nothing
      const auto segment_rect_px = sf::FloatRect{
         {(std::min(from_m.x, to_m.x) * PPM) - grab_tolerance_px, (std::min(from_m.y, to_m.y) * PPM) - grab_tolerance_px},
         {(std::fabs(to_m.x - from_m.x) * PPM) + 2.0f * grab_tolerance_px, (std::fabs(to_m.y - from_m.y) * PPM) + 2.0f * grab_tolerance_px}
      };

      // a segment is short enough that its own bounding box is a fair stand-in for the segment itself
      if (sfcompat::findIntersection(rect_px, segment_rect_px).has_value())
      {
         return true;
      }
   }

   return false;
}

void GrabRope::makeChainCarryable()
{
   // Rope spaces its links a segment apart but gives every one of them the same fixed 0.025 m collision
   // box, so a link's rotational inertia has nothing to do with the joint arm it swings on - roughly
   // 1e-6 against 0.19 m here. that is stable enough for a short decorative rope and comes apart over
   // seconds for a long one: measured at rest, a 20 link chain drifted to twice its own length. it also
   // puts the centre of mass exactly on the link's own pivot:
   //
   //     joint  o---- link body origin, and the default centre of mass, sit here
   //            |     -> gravity acts on the pivot, produces no torque about it, so a slack link's
   //            |        rotation is unconstrained and points wherever momentum left it. that rotation
   //     next   o        decides where the next joint goes, so a loose chain folds into a knot.
   //     joint
   //
   // both are fixed by describing each link as what it actually represents: a rod one segment long,
   // hanging from its own pivot. b2MassData::I is measured about the local origin, which is the pivot,
   // and for a rod about its end that is mass * length^2 / 3.
   const auto link_mass = _weight_kg_per_m * _segment_length_m;

   for (auto* chain_element : _chain_elements)
   {
      b2MassData mass_data;
      mass_data.mass = link_mass;
      mass_data.center = b2Vec2{0.0f, _segment_length_m * 0.5f};
      mass_data.I = link_mass * _segment_length_m * _segment_length_m / 3.0f;
      chain_element->SetMassData(&mass_data);
   }
}
