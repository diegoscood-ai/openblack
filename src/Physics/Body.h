/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Physics/CollideBoxes.h"
#include "Physics/PhysicsData.h"

namespace openblack::physics
{
class Ground;

/// One step of the physics; twenty of them make a game turn of 0.1 s
inline constexpr float k_StepSeconds = 0.005f;
inline constexpr int k_StepsPerTurn = 20;
inline constexpr float k_Gravity = 9.81f;
/// How far ahead along its motion a body tests its contacts
inline constexpr float k_LookAheadSeconds = 0.06f;
/// No body moves faster than this, nor does the hand throw faster
inline constexpr float k_MaxSpeed = 124.0f;
/// From 15000 counts on, a body's rest limit is its count times this: a fifteen-thousandth, as a float
inline constexpr float k_RestLimitPerCount = 1.0f / 15000.0f;
/// How much denser a body under the sea grows at each step: a fifteen-thousandth, as a float
inline constexpr float k_SoakPerStep = 1.0f / 15000.0f;
/// No body spins faster than 3 pi radians a second, 3 pi as a float
inline constexpr float k_MaxSpin = 3.0f * std::numbers::pi_v<float>;

/// The share of a body's spin kept at each step: the share kept after a second to the power of the step's length, as
/// the game's C runtime works the power out on the FPU, stored as a float
[[nodiscard]] float SpinKeptPerStep(float angularKeep);

/// A contact's spring, damping and friction between two bodies: the softer spring and damping of the two, and 0.3 of
/// the smaller friction (each kept as its own when the two are equal)
struct ContactMaterial
{
	float stiffness {0.0f};
	float damping {0.0f};
	float friction {0.0f};
};
[[nodiscard]] ContactMaterial MixContactMaterials(const ContactMaterial& own, const ContactMaterial& other);
/// A contact point's push along its normal: on the step it first goes in, its depth times the spring; after that the
/// spring on that first depth plus the damping on how much deeper it has gone, 200 a second, scaled by the point's
/// ahead length over its length, multiplied in that order as the original does; never below 0, and 0 when it is
/// not a number
[[nodiscard]] float ContactPush(float stiffness, float damping, float depth, float firstDepth, float aheadLength, float length);

/// A vector made unit length as the original makes it: left as it is when all three are 0, else times the inverse of
/// its length summed z first
[[nodiscard]] glm::vec3 NormalisedAsTheOriginal(glm::vec3 v);
/// A direction turned by a body's rows (row k the k-th column of `rows`), summed as the original sums it: x from its z,
/// y and x terms in that order, y and z from their x, y and z terms
[[nodiscard]] glm::vec3 TurnByRows(const glm::mat3& rows, glm::vec3 v);

/// What a step did to a body
enum class StepResult
{
	None,    ///< static, or resting and not touched
	Moved,   ///< 1
	Stopped, ///< 2: came to rest, EndPhysics
	Knocked, ///< 3: a resting body was knocked and must become a physics object
	Delete,  ///< 4: below -4 R
};

/// One part of a skeleton the physics tests points against as an ellipsoid: the box of the part in its own space and
/// where that space stands in the world
struct Ellipsoid
{
	glm::vec3 boxMin {0.0f};
	glm::vec3 boxMax {0.0f};
	glm::mat4 localToWorld {1.0f};
	glm::mat4 worldToLocal {1.0f};
};

/// Where a line through a point first meets something
struct RayHit
{
	glm::vec3 point;
	glm::vec3 normal;
};

/// The skeleton part a line through a point meets first, by how far along the line (negative is behind the point)
[[nodiscard]] std::optional<std::pair<RayHit, float>> EllipsoidHit(std::span<const Ellipsoid> bones, glm::vec3 point,
                                                                   glm::vec3 direction);

/// The shape of a body before it is placed in the world
struct Shape
{
	/// The points, about the centre of mass, already scaled
	std::vector<glm::vec3> points;
	/// Triangles of points, the faces other bodies' points hit
	std::vector<std::array<uint32_t, 3>> faces;
	/// The centre of mass in the model's own units, unscaled
	glm::vec3 centreOfMass {0.0f};
	/// The farthest point from the centre of mass, scaled
	float radius {0.0f};
	/// Multiplies the air drag once the body is set up
	float dragFactor {1.0f};
};

/// The rigid body: the vertex cloud of a mesh as point masses, penalty contacts
/// (a spring and a Coulomb friction anchor per vertex, tested 0.06 s ahead) against the landscape, the sea and the
/// triangles of other bodies, integrated with semi-implicit Euler in 0.005 s substeps.
///
/// The original accumulates torques as F x r and rotates the row axes by -|w| dt; both signs cancel, so this port uses
/// r x F and rotates the column axes by +|w| dt, which gives the same motion.
class Body
{
public:
	struct Point
	{
		float firstDepth {0.0f};  ///< penetration at the first substep of the current contact (0 = none)
		glm::vec3 anchor {0.0f};  ///< friction anchor (world)
		glm::vec3 local {0.0f};   ///< (mesh vertex - com) x scale
		float length {0.0f};      ///< |local|
		float aheadLength {0.0f}; ///< |R local + v 0.06|, at least 0.001
		float depth {0.0f};       ///< penetration this substep (> 0 inside)
		glm::vec3 contact {0.0f}; ///< contact point on the surface
		glm::vec3 world {0.0f};   ///< predicted position R local + T + v 0.06
		glm::vec3 normal {0.0f};  ///< contact normal, then the contact force
		Body* other {nullptr};    ///< contact partner, null for the landscape
	};

	struct Face
	{
		std::array<uint32_t, 3> indices {};
		glm::vec3 localNormal {0.0f};
		glm::vec3 worldNormal {0.0f};
	};

	/// The rest counter = -(scale x mesh half height x 1000). meshHeight is the half height.
	void Initialise(float scale, float meshHeight);
	void SetUpConstants(float mass, const PhysicsData& data, bool dynamic);
	/// The body from a model's shape (shapes::FromModel), then SetUpInertia + SetUpPos, with the object's rotation (unit
	/// columns) and origin; the shape's drag factor is not applied.
	void Build(const Shape& shape, const glm::mat3& rotation, glm::vec3 origin);
	/// A hand-built body (trees, villagers and animals): vertices already scaled and about
	/// the centre of mass, the centre of mass in mesh units, the radius, and the drag factor applied after
	/// SetUpInertia.
	void BuildShape(std::span<const glm::vec3> local, std::span<const std::array<uint32_t, 3>> triangles, glm::vec3 com,
	                float radius, float dragFactor, const glm::mat3& rotation, glm::vec3 origin, float inertiaFactor = 1.0f,
	                bool rowsScaled = false);
	/// The pose from the object's rotation (unit columns, times the body's scale here) and origin; with
	/// rowsScaled the rows already are the object's world matrix with its scale and are
	/// used as they are, as the body's rows.
	void SetUpPos(const glm::mat3& rotation, glm::vec3 origin, bool rowsScaled = false);
	/// The pose a saved game holds: the body's unit rows and its centre of mass in the world as they are, its points and
	/// faces placed by them as SetUpPos places them
	void RestorePose(const glm::mat3& axes, glm::vec3 centre);
	/// Optionally align to the slope, then lower (or raise) the body until its lowest
	/// vertex touches the landscape; with noPullDown it is only raised.
	void SettleOnLand(const Ground& ground, bool noPullDown, bool alignToSlope);

	// One substep, in ProcessTurn's order
	void ClearForces();
	void TouchGround(const Ground& ground);
	void TouchFaces(Body& b);
	void ApplyContacts();
	/// One point's contact for a step, with the material it touches: none when it is not in (its anchor goes to its
	/// contact); else the push along its normal and the friction towards its anchor, held up to the push times the
	/// friction and the anchor dragged along past that. The point's normal becomes that force, which is returned
	[[nodiscard]] static std::optional<glm::vec3> PointContact(Point& q, const ContactMaterial& material);
	/// How deep a point predicted along its motion went into another body: its ahead length less the hit's distance
	/// from this body's centre along the point's direction, over that length (the dot summed z first, as the original)
	[[nodiscard]] static float ContactDepth(float aheadLength, glm::vec3 hit, glm::vec3 centre, glm::vec3 direction);
	/// Where one of a body's points, predicted along its motion, meets another body's faces in a step
	struct FaceContact
	{
		glm::vec3 hit {0.0f};
		glm::vec3 normal {0.0f};
		float depth {0.0f};
	};
	/// What a body's predicted point `q` meets of another body in one step: nothing unless the point is nearer the other's
	/// centre than its radius (the squares summed z first); else the face the segment from the body's own `centre` to
	/// the point crosses from outside, nearest the point (RayAgainstFaces), and how deep the point went past it
	/// (ContactDepth). It tests where the point is predicted at this step, not the path swept since the last one: a
	/// point beyond the other's radius, or one whose body's centre is already inside the other's shell, meets nothing
	[[nodiscard]] static std::optional<FaceContact> PointMeetsFaces(const Point& q, glm::vec3 centre, glm::vec3 otherCentre,
	                                                                float otherRadius, std::span<const Point> otherPoints,
	                                                                std::span<const Face> otherFaces);
	/// The same along a given way (a body with boxes looks along PointDirection's)
	[[nodiscard]] static std::optional<FaceContact> PointMeetsFaces(const Point& q, glm::vec3 centre, glm::vec3 otherCentre,
	                                                                float otherRadius, std::span<const Point> otherPoints,
	                                                                std::span<const Face> otherFaces, glm::vec3 direction);
	/// The way a body's point looks for another body: from the body's own centre out through the point; for a body with
	/// boxes, from the point towards the other's centre, made unit (1 over the root of the squares summed z, y, x) unless
	/// it is nothing
	[[nodiscard]] static glm::vec3 PointDirection(glm::vec3 point, glm::vec3 centre, glm::vec3 otherCentre, bool ownBoxes);
	/// What a body's predicted point meets of another body with boxes (a creature's): nothing unless the point is nearer
	/// the other's centre than its radius; else the nearest of the boxes' ellipsoids along `direction`
	/// (collide_boxes::NearestImpact), counted only when it lies from 0 to the point's ahead length along the way from
	/// the body's centre, and how deep the point went past it (ContactDepth)
	[[nodiscard]] static std::optional<FaceContact> PointMeetsBoxes(const Point& q, glm::vec3 centre, glm::vec3 direction,
	                                                                glm::vec3 otherCentre, float otherRadius,
	                                                                std::span<const collide_boxes::Box> otherBoxes);
	/// The boxes the body is met through instead of its faces, as a creature's bones are: placed once a pose
	void SetCollideBoxes(std::vector<collide_boxes::Box> boxes) { _collideBoxes = std::move(boxes); }
	[[nodiscard]] const std::vector<collide_boxes::Box>& CollideBoxes() const { return _collideBoxes; }
	/// The body's centre and radius set as they are (a creature's posed sphere, once a pose)
	void SetSphere(glm::vec3 centre, float radius)
	{
		_centre = centre;
		_radius = radius;
	}
	/// The nearest of `faces` (over `points`' world positions, each face's plane from its points) met by the ray back
	/// from `point` along -direction, its crossing
	[[nodiscard]] static bool RayBehindFaces(std::span<const Point> points, std::span<const Face> faces, glm::vec3 point,
	                                         glm::vec3 direction, glm::vec3& hit);
	/// The nearest of `faces` (over `points`' world positions, the faces' world normals as given) that the segment from
	/// point - direction to point crosses from outside, its crossing and normal
	[[nodiscard]] static bool RayAgainstFaces(std::span<const Point> points, std::span<const Face> faces, glm::vec3 point,
	                                          glm::vec3 direction, glm::vec3& hit, glm::vec3& normal);
	StepResult Integrate();

	/// The object's origin from the body, T - (s R) com in the original's order:
	/// each row times the scale first, then t0 = ((r2.x cz) + (r1.x cy)) + (cx r0.x), t1 = ((r2.y cz) +
	/// (r0.y cx)) + (r1.y cy), t2 = ((r2.z cz) + (r0.z cx)) + (r1.z cy), float products and sums.
	[[nodiscard]] glm::vec3 ObjectOrigin() const;
	/// The same origin for another pose of the body, as the drawing between turns works it out: each row times the
	/// scale first, then t_i = ((r1_i cy) + (r2_i cz)) + (r0_i cx), float products and sums, the centre less t
	[[nodiscard]] glm::vec3 ObjectOrigin(const glm::mat3& rotation, glm::vec3 centre) const;
	[[nodiscard]] const glm::mat3& Axes() const { return _axes; }
	[[nodiscard]] glm::vec3 Centre() const { return _centre; }
	[[nodiscard]] float Radius() const { return _radius; }
	/// The scale the body was made with (the object's then), which its drawing between turns scales the rows by
	[[nodiscard]] float Scale() const { return _scale; }
	[[nodiscard]] float Mass() const { return _mass; }
	[[nodiscard]] const std::vector<Point>& Points() const { return _points; }
	[[nodiscard]] const std::vector<Face>& Faces() const { return _faces; }
	[[nodiscard]] int Contacts() const { return _contacts; }
	[[nodiscard]] int RestCounter() const { return _restCounter; }
	/// The force and turning force summed this substep
	[[nodiscard]] glm::vec3 Force() const { return _force; }
	[[nodiscard]] glm::vec3 Torque() const { return _torque; }
	/// The air drag, once set up, and the inverse of the inertia, row by row
	[[nodiscard]] float Drag() const { return _drag; }
	/// The speed the last step left
	[[nodiscard]] float Speed() const { return _speed; }
	[[nodiscard]] const std::array<std::array<float, 3>, 3>& InverseInertia() const { return _inverseInertia; }

	glm::vec3 velocity {0.0f};
	/// Angular momentum (world).
	glm::vec3 angularMomentum {0.0f};
	glm::vec3 externalForce {0.0f};
	glm::vec3 externalTorque {0.0f};
	float density {0.8f};
	Body* lastHit {nullptr};
	bool resting {false};
	bool justSetUp {false};
	bool touched {false};
	bool inWater {false};

	/// No more drag, in the air or in the water (a script's aimed throw, SET_TARGET)
	void ClearDrag() { _drag = 0.0f; }

	/// Sets the angular velocity (world) through the inertia tensor.
	void SetAngularVelocity(glm::vec3 omega);
	/// As AddObject sets it: w is in the body's axes and the original's sign; t_x = ((M3 wy +
	/// M6 wz) + M0 wx) + 0, t_y = ((M1 wx + M4 wy) + M7 wz) + 0, t_z = ((M2 wx + M5 wy) + M8 wz) + 0 (M = the inertia
	/// tensor, its translation zeroed by SetUpInertia), L_i = ((t_z r2_i + t_y r1_i) + t_x r0_i) with the body's
	/// rows, stored negated (this port's sign).
	void SetAngularVelocityFromBody(glm::vec3 w);
	/// At the hand's release: the angular momentum = h M (the inertia tensor, no body rotation; its
	/// translation is zeroed by SetUpInertia, (inferred) so not added), in the original's order of float products and
	/// sums: x = (I00 hx + I20 hz) + I10 hy, y = (I21 hz + I01 hx) + I11 hy, z = (I22 hz + I02 hx) + I12 hy. The original's
	/// angular momentum is the opposite of this port's (its torque is F x r, see the class comment), so the result is
	/// stored negated (an exact sign change).
	void SetAngularMomentumFromHand(glm::vec3 h);
	/// The value SetAngularMomentumFromHand stores, for a tensor `inertia` ([row][col] as the original's):
	/// -(((I00 hx + I20 hz) + I10 hy) + 0, ((I21 hz + I01 hx) + I11 hy) + 0, ((I22 hz + I02 hx) + I12 hy) + 0); the + 0
	/// is the added zeroed translation, which makes a -0 a +0
	[[nodiscard]] static glm::vec3 HandAngularMomentum(const std::array<std::array<float, 3>, 3>& inertia, glm::vec3 h);
	/// The prediction's drawn origin: the normalised rows (glm's columns) times the
	/// scale, t_i = ((cz m(6+i)) + (cy m(3+i))) + (cx m(i)) with the body's com (cy in
	/// the middle for every i, unlike ObjectOrigin), origin = centre - t
	[[nodiscard]] glm::vec3 DrawOrigin(const glm::mat3& rows, glm::vec3 centre) const;
	[[nodiscard]] static glm::vec3 DrawOrigin(const glm::mat3& rows, glm::vec3 centre, float scale, glm::vec3 com);
	/// For RaiseClearOfWhatIsUnder: the largest dot(q - hit, direction)
	/// over this body's vertices q whose ray back along -direction meets a face of `other` (RayBehindVsFaces), 0 if none.
	/// With direction (0, -1, 0) it is how far this body must go up for its vertices to leave `other` through its top.
	[[nodiscard]] float OverlapDepth(const Body& other, glm::vec3 direction) const;
	/// ProcessTurn's end of turn for a resting proxy: the centre goes to the object's position plus
	/// its centre of mass through the current rows, scaled
	void FollowObject(glm::vec3 objectPosition);

private:
	void SetUpInertia();
	/// The points' world places and contacts and the faces' world normals from the rows and the centre
	void PlaceByPose();
	[[nodiscard]] glm::vec3 BodyOmega() const;
	/// The face entry nearest to the point on the ray point + t direction, t < 0 (unbounded), among the
	/// faces facing against the direction (dot(n, direction) < -0.0001 with n = (v1 - v0) x (v2 - v0), not unit).
	bool RayBehindVsFaces(glm::vec3 point, glm::vec3 direction, glm::vec3& hit) const;

	float _scale {1.0f};
	glm::mat3 _axes {1.0f};   ///< columns = body axes in the world
	glm::vec3 _centre {0.0f}; ///< world centre of mass (the translation of the body's matrix)
	glm::vec3 _aheadCentre {0.0f};
	glm::vec3 _centreOfMass {0.0f}; ///< centre of mass in (unscaled) mesh space
	float _speed {0.0f};
	float _mass {1.0f};
	float _stiffness {0.0f};
	float _damping {0.0f};
	float _friction {1.0f};
	float _spinKeptPerStep {1.0f};
	float _drag {0.0f};
	float _radius {0.0f};
	bool _dynamic {true};
	int _contacts {0};
	int _restCounter {0};
	glm::vec3 _force {0.0f};  ///< this substep's force accumulator
	glm::vec3 _torque {0.0f}; ///< this substep's torque accumulator
	/// Inverse inertia tensor in the original's [row][column] indexing (the tensor keeps its I[1][2] = -xz bug).
	std::array<std::array<float, 3>, 3> _inverseInertia {};
	std::array<std::array<float, 3>, 3> _inertia {};
	std::vector<Point> _points;
	std::vector<Face> _faces;
	std::vector<collide_boxes::Box> _collideBoxes;
};
} // namespace openblack::physics
