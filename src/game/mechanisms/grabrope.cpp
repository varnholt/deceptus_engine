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
      _length_limits.push_back(static_cast<b2DistanceJoint*>(world.CreateJoint(&limit_def)));
   }
}

void GrabRope::setLengthLimit(size_t element_index, float slack_m)
{
   const auto rope_above_m = (static_cast<float>(element_index) * _segment_length_m) + chain_element_pivot_offset_m;
   _length_limits[element_index]->SetMaxLength(rope_above_m + slack_m);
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
   for (auto* chain_element : _chain_elements)
   {
      makeFree(chain_element);
   }
}

void GrabRope::makeFree(b2Body* chain_element) const
{
   // box2d recomputes the mass from the fixture whenever the body type changes, so it is set again here
   chain_element->SetType(b2_dynamicBody);

   const auto link_mass = _weight_kg_per_m * _segment_length_m;

   b2MassData mass_data;
   mass_data.mass = link_mass;
   mass_data.center = b2Vec2{0.0f, _segment_length_m * 0.5f};
   mass_data.I = link_mass * _segment_length_m * _segment_length_m / 3.0f;
   chain_element->SetMassData(&mass_data);
}

void GrabRope::holdStraight(b2Body* holder, const b2Vec2& local_hand_m, float hand_element_position)
{
   const auto hand_m = holder->GetWorldPoint(local_hand_m);
   layStraight(hand_m, holder->GetLinearVelocityFromWorldPoint(hand_m), hand_element_position);
   tieBelowHand(holder, local_hand_m, hand_element_position);
}

void GrabRope::layStraight(const b2Vec2& hand_m, const b2Vec2& hand_velocity_mps, float hand_element_position)
{
   const auto anchor_m = getAnchorLocalPosition();
   const auto anchor_to_hand_m = hand_m - anchor_m;
   const auto hand_distance_m = anchor_to_hand_m.Length();

   if ((hand_distance_m < b2_epsilon) || (hand_element_position <= 0.0f))
   {
      return;
   }

   const auto direction = (1.0f / hand_distance_m) * anchor_to_hand_m;

   // a link's body hangs along its local y axis
   const auto angle = std::atan2(-direction.x, direction.y);

   // the straight part turns about the suspension point as the hand swings around it
   const auto angular_velocity = b2Cross(anchor_to_hand_m, hand_velocity_mps) / (hand_distance_m * hand_distance_m);

   // the links keep their spacing even while the hand has not caught up with the hold yet, which happens
   // all the time on the way down: squeezed towards the anchor they would hold him back. only a hand above
   // the link it holds on to makes them share the shorter line. the held link always stays above the hand:
   // box2d keeps a distance joint at least a linear slop long, so a hand below it could never pass it
   const auto held_element_index = std::floor(hand_element_position);
   const auto room_above_hand_m = hand_distance_m - chain_element_pivot_offset_m - b2_linearSlop;
   const auto spacing_m =
      (held_element_index > 0.0f) ? std::clamp(room_above_hand_m / held_element_index, 0.0f, _segment_length_m) : _segment_length_m;

   for (auto element_index = 0u; element_index < _chain_elements.size(); element_index++)
   {
      auto* chain_element = _chain_elements[element_index];

      if (static_cast<float>(element_index) > hand_element_position)
      {
         if (chain_element->GetType() != b2_dynamicBody)
         {
            makeFree(chain_element);
         }

         continue;
      }

      chain_element->SetType(b2_kinematicBody);

      const auto position_m = anchor_m + ((static_cast<float>(element_index) * spacing_m) + chain_element_pivot_offset_m) * direction;
      chain_element->SetTransform(position_m, angle);
      chain_element->SetLinearVelocity(b2Cross(angular_velocity, position_m - anchor_m));
      chain_element->SetAngularVelocity(angular_velocity);
   }
}

void GrabRope::tieBelowHand(b2Body* holder, const b2Vec2& local_hand_m, float hand_element_position)
{
   const auto held_element_index = static_cast<size_t>(std::max(0.0f, std::floor(hand_element_position)));
   const auto element_below_index = held_element_index + 1;

   // the next link hangs by whatever rope is left between the hand and it. the hold already says where the
   // hand will be at the end of the coming step, which is when box2d asks for the length: measured from where
   // the hand is now, the rope below would sink along with a hand climbing down
   const auto tie_length_m = std::max(b2_linearSlop, (static_cast<float>(element_below_index) - hand_element_position) * _segment_length_m);

   const auto is_same_tie = (_cut_element_index == held_element_index) &&
                            ((local_hand_m - _hand_tie_local_anchor).Length() < MPP);
   if (is_same_tie)
   {
      if (_hand_tie)
      {
         auto* tie = static_cast<b2DistanceJoint*>(_hand_tie);
         tie->SetLength(tie_length_m);
         tie->SetMaxLength(tie_length_m);
      }

      return;
   }

   untieFromHand();

   if (element_below_index >= _chain_elements.size())
   {
      return;
   }

   auto* held_element = _chain_elements[held_element_index];
   auto* element_below = _chain_elements[element_below_index];
   auto* world = held_element->GetWorld();

   for (auto* joint_edge = held_element->GetJointList(); joint_edge; joint_edge = joint_edge->next)
   {
      if ((joint_edge->other == element_below) && (joint_edge->joint->GetType() == e_revoluteJoint))
      {
         world->DestroyJoint(joint_edge->joint);
         break;
      }
   }

   _cut_element_index = held_element_index;
   _hand_tie_local_anchor = local_hand_m;

   // a rope-style link: it carries the rope below, and it never pushes the rope, or him, around
   b2DistanceJointDef tie_def;
   tie_def.bodyA = holder;
   tie_def.bodyB = element_below;
   tie_def.localAnchorA = local_hand_m;
   tie_def.localAnchorB = b2Vec2{0.0f, -chain_element_pivot_offset_m};
   tie_def.length = tie_length_m;
   tie_def.minLength = 0.0f;
   tie_def.maxLength = tie_length_m;
   tie_def.stiffness = 0.0f;
   tie_def.damping = 0.0f;
   tie_def.collideConnected = false;
   _hand_tie = world->CreateJoint(&tie_def);

   // the tie alone cannot carry the rope below while he climbs down: his hand moves towards the rope, so the
   // tie never pulls, and the rope falls until the limits further down catch it, stretched into waves. the
   // suspension point does not move, so a limit from there exactly as long as the rope above holds it in place
   setLengthLimit(element_below_index, 0.0f);
}

void GrabRope::untieFromHand()
{
   if (!_cut_element_index.has_value())
   {
      return;
   }

   auto* upper_element = _chain_elements[_cut_element_index.value()];
   auto* world = upper_element->GetWorld();

   if (_hand_tie)
   {
      world->DestroyJoint(_hand_tie);
      _hand_tie = nullptr;
   }

   // the same joint Rope builds between two links: the upper link's lower end holds the lower link's pivot
   b2RevoluteJointDef joint_def;
   joint_def.bodyA = upper_element;
   joint_def.bodyB = _chain_elements[_cut_element_index.value() + 1];
   joint_def.localAnchorA = b2Vec2{0.0f, _segment_length_m - chain_element_pivot_offset_m};
   joint_def.localAnchorB = b2Vec2{0.0f, -chain_element_pivot_offset_m};
   joint_def.referenceAngle = 0.0f;
   joint_def.collideConnected = false;
   world->CreateJoint(&joint_def);

   setLengthLimit(_cut_element_index.value() + 1, _segment_length_m);

   _cut_element_index.reset();
}

void GrabRope::releaseStraightHold()
{
   untieFromHand();

   // the links keep the velocity the straight part had, so the rope swings on where the player let go
   for (auto* chain_element : _chain_elements)
   {
      if (chain_element->GetType() != b2_dynamicBody)
      {
         makeFree(chain_element);
      }
   }
}
