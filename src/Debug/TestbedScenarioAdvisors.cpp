/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The testbed's scenarios of the advisor spirits: the good and evil spirits flying out from their corners of the
// screen and back, with the rainbow trails they leave as they fly; the advisors told by the scripts to come out, cling
// to the bottom of the screen, point and act, and appear and vanish in smoke; the good spirit pointing at the land, from
// near the screen and from the world; the good spirit saying a line, its mouth moving with its voice, and a line whose
// recording carries gestures; the dialogue's texts under a full screen film; the help's did-you-know bubble over a
// tapped sign; the advisors' remark on a wrecked building and their answers to the Help key; and the good advisor
// telling of the player's creature learning a miracle

#include <utility>
#include <vector>

#include <SDL_scancode.h>

#include "Creature/CreatureDesires.h"
#include "Input/BindableActions.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

constexpr size_t k_Good = 0;
constexpr size_t k_Evil = 1;

/// Two texts for the dialogue, and the falling spell's film
constexpr size_t k_FirstText = 4431;
constexpr size_t k_SecondText = 4432;
/// The script music type of the missionaries' song's first verse (help::karaoke), and a line of its words (the fourth,
/// five words: HELP_TEXT_MISSIONARY_SONG_VERSE1_04)
constexpr size_t k_FirstVerseMusic = 51;
constexpr size_t k_VerseLineText = 4765;
/// The keypad's Enter key, the dialogue's key in the original
constexpr size_t k_SkipKey = SDL_SCANCODE_KP_ENTER;
constexpr size_t k_FallingSpellFilm = 1;
/// A text whose control codes ask for three keys, Tilt/Rotate On, Move Left and Move Right: the one Land 1's rotating
/// demo says once it has played (HELP_TEXT_HAND_DEMO_USE_KEYBOARD_01)
constexpr size_t k_KeysText = 5141;

/// The did-you-know sign's tip, a help text of the miracles' category
constexpr uint32_t k_Tip = 4127;
/// The sign stands 30 units north of the middle; the camera is about 20 units from it
constexpr glm::vec2 k_SignAt {0.0f, 30.0f};
/// Far enough west of the camera's line that the point the bubble hangs from is a little past the left edge of a
/// 1024 x 768 screen, with the horizontal field of view of 70 degrees, while the sign itself is still partly on it
constexpr glm::vec2 k_EdgeSignAt {-14.7f, 30.0f};
/// Where on the screen (a share of its width and height) the pointer rests on help.tip_bubble's open bubble, above
/// the sign
constexpr glm::vec2 k_BubblePointer {0.62f, 0.16f};
/// The pointer's buttons: the right is the Action button, the left the grab (the Move binding)
constexpr size_t k_ActionButton = 3;
constexpr size_t k_GrabButton = 1;
/// The spot on the land the good spirit points at: the middle of the map, in the testbed camera's view
constexpr glm::vec2 k_PointedAt {0.0f, 0.0f};
/// The line the good spirit says: the first of the advisors' voices, about five seconds long
constexpr uint32_t k_SpiritLine = 1;
/// A line whose recording's cue labels carry gestures: about two seconds, confused from its start ("[TE confused]" at
/// 0) and a shrug 1.65 s in ("[TA shrug]" at sample 36484 of 22050 a second)
constexpr uint32_t k_GestureLine = 26;

testbed_fixtures::Fixtures TipSign(glm::vec2 at)
{
	return {.highlights = {{.info = ecs::script_highlight::Info::DidYouKnow,
	                        .at = at,
	                        .tip = testbed_fixtures::Highlight::Tip {.text = k_Tip, .category = DykCategory::Miracles}}}};
}

Command Spirit(Kind kind, size_t spirit, float delay)
{
	return {.kind = kind, .delaySeconds = delay, .value = spirit};
}

using Action = Command::AdvisorAction;

Command Tell(size_t advisor, Action action, float delay, glm::vec2 point = glm::vec2(0.0f), uint32_t anim = 0)
{
	return {.kind = Kind::Advisor, .delaySeconds = delay, .point = point, .value = advisor, .advisor = action, .anim = anim};
}

/// The miracle the creature is shown: the fireball, which needs no other miracle known first
constexpr size_t k_ShownMiracle = 1;
/// Fully grown up, the stage from which the creature gives help
constexpr size_t k_HelpStage = 13;
/// A sighting counts again only some way after the last: five seconds, and a little more
constexpr float k_SightingSeconds = 6.0f;
/// The tiger learns the fireball at its 27th sighting (18 times to see, by the tiger's 1.5), nearly at its 21st (three
/// quarters); ten more, a minute after the learnt one, have it told again
constexpr int k_Sightings = 38;

/// Looking over the middle of the map from a little way off
Framing AdvisorsFraming()
{
	return {.shot = Shot::Overview, .include = {{-40.0f, -40.0f}, {40.0f, 40.0f}}, .distance = 1.0f};
}
} // namespace

void testbed_scenarios::AddAdvisorScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "advisors.trails",
	    .name = "The advisor spirits' rainbow trails",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, the good spirit flies out from its corner of the screen "
	                   "after two seconds and the evil one half a second later, each to a spot of its own on the screen. "
	                   "Four seconds later both fly back home, and two seconds after that it starts again.",
	    .expected = "Each spirit leaves a rainbow trail behind it as it flies, a ribbon that fades towards its tail, and "
	                "the trail shrinks back into the spirit once it hovers still. The ribbon's faintest fringe, where the "
	                "texture's alpha times the trail's fade is under 5 of 255, is not drawn.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {Spirit(Kind::SpiritOut, k_Good, 2.0f), Spirit(Kind::SpiritOut, k_Evil, 0.5f),
	                 Spirit(Kind::SpiritHome, k_Good, 4.0f), Spirit(Kind::SpiritHome, k_Evil, 0.0f)},
	    .repeatFrom = 0,
	});
	all.push_back({
	    .id = "advisors.point",
	    .name = "The good advisor spirit pointing at the land",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, the good spirit flies out from its corner of the screen "
	                   "after two seconds. Two seconds later it points at the middle of the map, as a script's "
	                   "SPIRIT_POINT_POS does; four seconds after that it points at the same spot again, this time "
	                   "flying out into the world beside it. Four seconds later it flies back home, and two seconds "
	                   "after that it starts again.",
	    .expected = "Near the screen the spirit raises its pointing arm over a quarter of a second, the arm turning as "
	                "it rises, holds it towards the spot, then lowers it the same way as it stops. In the world it flies "
	                "out beside the spot, lit by the land there, and points at it from there.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {Spirit(Kind::SpiritOut, k_Good, 2.0f),
	                 Tell(k_Good, Action::PointAtLand, 2.0f, k_PointedAt),
	                 {.kind = Kind::Advisor,
	                  .delaySeconds = 4.0f,
	                  .point = k_PointedAt,
	                  .value = k_Good,
	                  .gentle = true,
	                  .advisor = Action::PointAtLand},
	                 Spirit(Kind::SpiritHome, k_Good, 4.0f)},
	    .repeatFrom = 0,
	});
	all.push_back({
	    .id = "advisors.talk",
	    .name = "The good advisor spirit saying a line",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, the good spirit flies out from its corner of the screen "
	                   "after two seconds. Two seconds later it says the first line of the advisors' voices, about five "
	                   "seconds long, as a script's text in its voice does. Seven seconds later it flies back home, and "
	                   "two seconds after that it starts again.",
	    .expected = "While the line is heard the spirit comes closer and its mouth moves with the voice, from the first "
	                "frame the line sounds, its three vowel shapes following the syllables; the mouth is worked out in "
	                "the spirit's own update, so it moves on the same frame as the sound it follows. Before the line "
	                "and after it the mouth stays shut.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {Spirit(Kind::SpiritOut, k_Good, 2.0f),
	                 {.kind = Kind::SpiritSay, .delaySeconds = 2.0f, .value = k_Good, .spiritLine = k_SpiritLine},
	                 Spirit(Kind::SpiritHome, k_Good, 7.0f)},
	    .repeatFrom = 0,
	});
	all.push_back({
	    .id = "advisors.gesture",
	    .name = "The good advisor spirit's gestures from its line's recording",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, the good spirit flies out from its corner of the screen "
	                   "after two seconds. Two seconds later it says a line of the advisors' voices, about two seconds "
	                   "long, whose recording marks two gestures: a confused face from its start and a shrug 1.65 s in. "
	                   "Five seconds later it flies back home, and two seconds after that it starts again.",
	    .expected = "As the line starts the spirit's face turns confused, and about a second and a half into it, before "
	                "the line ends, the spirit shrugs; each gesture comes on the frame the line's time first passes its "
	                "mark. Without the recording's labels it would say the line with neither.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {Spirit(Kind::SpiritOut, k_Good, 2.0f),
	                 {.kind = Kind::SpiritSay, .delaySeconds = 2.0f, .value = k_Good, .spiritLine = k_GestureLine},
	                 Spirit(Kind::SpiritHome, k_Good, 5.0f)},
	    .repeatFrom = 0,
	});
	all.push_back({
	    .id = "dialogue.under_falling_film",
	    .name = "The dialogue under the falling spell's film",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, a text is shown in the dialogue after a second, waiting "
	                   "for a click. Two seconds later a second text is given and, on the same frame, the falling "
	                   "spell's film starts: the game pauses and the world is no longer drawn, only the film.",
	    .expected = "While the film plays, neither the dialogue's box nor its words are drawn over it; the click cue "
	                "and the key icons still are.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {{.kind = Kind::ShowText, .delaySeconds = 1.0f, .value = k_FirstText},
	                 {.kind = Kind::ShowText, .delaySeconds = 2.0f, .value = k_SecondText},
	                 {.kind = Kind::PlayFilm, .delaySeconds = 0.0f, .value = k_FallingSpellFilm}},
	});
	all.push_back({
	    .id = "dialogue.song_karaoke",
	    .name = "The missionaries' song sung under its text",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, a line of the missionaries' song (five words) is shown "
	                   "in the dialogue after a second, waiting for a click, and on the same frame the script starts the "
	                   "song's first verse; the log tells the verse's line and beat three times.",
	    .expected = "While the verse plays, in a language that follows the song (English does), a soft glowing box in "
	                "the word's colour at half its alpha sits behind the word of the newest text the verse's beat is "
	                "at, gliding to the next word in under a fifth of a second as the beat moves on; the words before "
	                "it are under the box, the sung word and those after it over it. Without the verse there is no box.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {{.kind = Kind::ShowText, .delaySeconds = 1.0f, .value = k_VerseLineText},
	                 {.kind = Kind::ScriptMusic, .delaySeconds = 0.0f, .value = k_FirstVerseMusic},
	                 {.kind = Kind::MusicState, .delaySeconds = 2.0f},
	                 {.kind = Kind::MusicState, .delaySeconds = 4.0f},
	                 {.kind = Kind::MusicState, .delaySeconds = 6.0f}},
	});
	all.push_back({
	    .id = "film.falling_creature",
	    .name = "The creature falling in the falling spell's film",
	    .facet = Facet::Appearance,
	    .description = "At noon, with the clock standing still, a tiger is held still for a second, then the falling "
	                   "spell's film starts: the game pauses and the world is no longer drawn, only the film and the "
	                   "copy of the creature falling in it.",
	    .expected = "Over the film, the creature's copy falls through the fall's camera, lit from above the film, in white "
	                "at first, then in the colours the spell gives it as it rises; it is hidden from 19.55 s to 27.35 s "
	                "of the film. Its eyes are drawn with it; the sparks and the light bursts in front of it.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .creatures = {{.species = CreatureType::Tiger, .hold = true, .pauseMind = true}},
	    .commands = {{.kind = Kind::PlayFilm, .delaySeconds = 1.0f, .value = k_FallingSpellFilm}},
	});
	all.push_back({
	    .id = "dialogue.skip_key",
	    .name = "The dialogue's text cut by its key",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, a text is shown in the dialogue after a second, waiting "
	                   "for a click; three seconds later the keypad's Enter key is held down for a second, then let go, "
	                   "with no click.",
	    .expected = "As the original reads that key, held, every frame: while it is down the text is taken as read, "
	                "as a click takes it, without its least time on the screen: its click cue goes and it no longer "
	                "waits for a click (the log's line of the key let go). The words stay, as nothing else is said.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {{.kind = Kind::ShowText, .delaySeconds = 1.0f, .value = k_FirstText},
	                 {.kind = Kind::KeyDown, .delaySeconds = 3.0f, .value = k_SkipKey},
	                 {.kind = Kind::KeyUp, .delaySeconds = 1.0f, .value = k_SkipKey}},
	});
	all.push_back({
	    .id = "dialogue.key_icons",
	    .name = "The dialogue's key icon for the camera keys",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, a text whose control codes ask for the keys of "
	                   "Tilt/Rotate On, Move Left and Move Right is shown in the dialogue after a second, waiting for a "
	                   "click, with the default bindings.",
	    .expected = "At the right of the box, in its top third, a key icon fades in naming the three bound keys, the "
	                "first, then \" + \" and the second, then \" / \" and the third (with the defaults, the right Shift key, "
	                "the left arrow and the right arrow); "
	                "the click cue is below it.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Testbed},
	    .commands = {{.kind = Kind::ShowText, .delaySeconds = 1.0f, .value = k_KeysText}},
	});
	all.push_back({
	    .id = "help.tip_bubble",
	    .name = "The did-you-know bubble over a tapped sign",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, a did-you-know sign with a tip of the miracles stands "
	                   "on the land north of the middle, with the camera looking at it from about 20 units. After a "
	                   "second the player's hand taps it, as the interface's tap does.",
	    .expected = "The sign lights and turns to face the camera, and the help's bubble opens over it: a rounded, "
	                "see-through blue box fading in towards its bottom, with a tail pointing down at the sign, and in it "
	                "the tip's words under the title, each line over its dark shadow. It stays while the sign is on "
	                "the screen. On the first did-you-know ever tapped the help also starts its script that explains "
	                "the signs, when the land's scripts have it.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Placed, .eye = {0.0f, 6.0f, 10.0f}, .look = {0.0f, 1.0f, 30.0f}},
	    .commands = {{.kind = Kind::TapHighlight, .delaySeconds = 1.0f, .point = k_SignAt}},
	    .fixtures = TipSign(k_SignAt),
	});
	all.push_back({
	    .id = "help.tip_bubble_edge",
	    .name = "The did-you-know bubble at the screen's edge",
	    .facet = Facet::Advisors,
	    .description = "As help.tip_bubble, with the sign at the left edge of the screen: the point over it that the "
	                   "bubble hangs from is just past the edge, while the sign itself is still partly on the screen. "
	                   "After a second the player's hand taps it.",
	    .expected = "The bubble is up while the sign is on the screen. As the original, it is drawn wherever the point "
	                "it hangs from falls across the screen, given up only nearer than the near clip, so its right part "
	                "shows at the left edge.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Placed, .eye = {0.0f, 6.0f, 10.0f}, .look = {0.0f, 1.0f, 30.0f}},
	    .commands = {{.kind = Kind::TapHighlight, .delaySeconds = 1.0f, .point = k_EdgeSignAt}},
	    .fixtures = TipSign(k_EdgeSignAt),
	});
	// The land grip both buttons force while the hand holds a ball, with the pointer on an open did-you-know bubble: the
	// interface's hand state as the scripts read it, the bubble kept as last picked through the forced grip
	all.push_back({
	    .id = "help.tip_bubble_forced_grip",
	    .name = "Both buttons force the land grip over an open did-you-know bubble",
	    .facet = Facet::Advisors,
	    .description = "As help.tip_bubble: the hand taps the sign and its bubble opens. Then the hand takes a toy ball, "
	                   "the pointer rests on the bubble, the left button is held, a second later the right button too, "
	                   "both are held a second and let go.",
	    .expected = "Holding the ball over the bubble the interface's hand state is Object In Hand (24). The right button "
	                "added to the held left ends the action for the land grip; as the original keeps the bubble as last "
	                "picked through that grip, the log's hand state lines read 24 on the turn after the force, then 28, "
	                "the bubble's, while both are held, and 24 again once they are let go.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Placed, .eye = {0.0f, 6.0f, 10.0f}, .look = {0.0f, 1.0f, 30.0f}},
	    .objects = {{.type = MobileStaticInfo::ToyBall, .offset = {4.0f, 22.0f}}},
	    .commands = {{.kind = Kind::TapHighlight, .delaySeconds = 1.0f, .point = k_SignAt},
	                 {.kind = Kind::HandTake, .delaySeconds = 1.0f, .object = 0},
	                 {.kind = Kind::PointerTo, .delaySeconds = 0.5f, .point = k_BubblePointer},
	                 {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_GrabButton},
	                 {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_ActionButton},
	                 {.kind = Kind::PointerRelease, .delaySeconds = 1.0f, .value = k_ActionButton},
	                 {.kind = Kind::PointerRelease, .delaySeconds = 0.0f, .value = k_GrabButton}},
	    // the readout: the interface's hand state each time it changes
	    .logHandState = true,
	    .fixtures = TipSign(k_SignAt),
	});
	// The same with the hand empty: the pointer picks the open bubble first, then both buttons force the land grip, and the
	// interface keeps the bubble as last picked through it
	all.push_back({
	    .id = "help.tip_bubble_forced_grip_empty",
	    .name = "Both buttons force the land grip over an open did-you-know bubble, the hand empty",
	    .facet = Facet::Advisors,
	    .description = "As help.tip_bubble_forced_grip without the ball: the hand taps the sign and its bubble opens, the "
	                   "pointer rests on the bubble, the Action button (the right) is held, which with the hand empty "
	                   "grips the bubble, a second later the grab (the left) too, both are held a second and let go.",
	    .expected = "With the empty hand over the bubble the hand state is the bubble's (28); the Action button on it grips "
	                "the bubble. The grab added to the held Action button ends that grip for the land grip, and as the "
	                "original keeps the bubble as last picked through that grip the log's hand state lines read 3 on "
	                "the turn after the force, then 28 while both are held.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Placed, .eye = {0.0f, 6.0f, 10.0f}, .look = {0.0f, 1.0f, 30.0f}},
	    .commands = {{.kind = Kind::TapHighlight, .delaySeconds = 1.0f, .point = k_SignAt},
	                 {.kind = Kind::PointerTo, .delaySeconds = 0.5f, .point = k_BubblePointer},
	                 {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_ActionButton},
	                 {.kind = Kind::PointerPress, .delaySeconds = 1.0f, .value = k_GrabButton},
	                 {.kind = Kind::PointerRelease, .delaySeconds = 1.0f, .value = k_GrabButton},
	                 {.kind = Kind::PointerRelease, .delaySeconds = 0.0f, .value = k_ActionButton}},
	    // the readout: the interface's hand state each time it changes
	    .logHandState = true,
	    .fixtures = TipSign(k_SignAt),
	});
	all.push_back({
	    .id = "advisors.out",
	    .name = "Both advisors come out",
	    .facet = Facet::Advisors,
	    .description = "The good advisor, then the evil one, is told to come out of its corner, as a challenge's script tells "
	                   "it.",
	    .expected = "Each flies in from beyond its edge of the screen, the good one from the right and the evil one from "
	                "the left, to a place in the middle half of the screen in a second, trailing a faint rainbow. There "
	                "they hover a few units in front of the camera, bobbing and drifting on smooth curves, keeping apart "
	                "from each other, from the pointer and from the middle of the screen, leaning as they move across and "
	                "blinking. The good advisor, a white-bearded sage, wears a flickering halo; the evil one is a small red "
	                "imp. Both are lit from beside the camera, not by the land.",
	    .environment = {.dispenserGrid = false},
	    .framing = AdvisorsFraming(),
	    .commands = {Tell(k_Good, Action::Out, 0.5f), Tell(k_Evil, Action::Out, 0.2f)},
	});
	all.push_back({
	    .id = "advisors.cling",
	    .name = "The advisors cling to the bottom of the screen",
	    .facet = Facet::Advisors,
	    .description = "Both advisors are told to cling near the bottom of the screen, as the help does for a short "
	                   "exchange, then to come out again.",
	    .expected = "Each slides off the bottom edge of the screen and holds on to it, only its upper half showing, turned "
	                "to face up from the edge, swinging a little as it clings. After five seconds each lets go and flies "
	                "back into the middle of the screen.",
	    .environment = {.dispenserGrid = false},
	    .framing = AdvisorsFraming(),
	    .commands = {Tell(k_Good, Action::Cling, 0.5f, {0.25f, 0.95f}), Tell(k_Evil, Action::Cling, 0.0f, {0.75f, 0.95f}),
	                 Tell(k_Good, Action::Out, 5.0f), Tell(k_Evil, Action::Out, 0.0f)},
	});
	all.push_back({
	    .id = "advisors.point_and_act",
	    .name = "The advisors point and act",
	    .facet = Facet::Advisors,
	    .description = "Both come out; the good advisor points at the land in front of the camera and the evil one at a "
	                   "point of the screen; then the good one plays a nod and the evil one laughs, each at a point of the "
	                   "screen, and the evil one turns furious.",
	    .expected = "Each raises the arm on the side of what it points at, the good one turning to the land and the evil "
	                "one to the upper right of the screen, and holds it there, its head turned towards it. Told to act, "
	                "each flies to its point on the screen, plays the anim once and goes back to hovering. The evil one's "
	                "face turns furious and calms down over a few seconds.",
	    .environment = {.dispenserGrid = false},
	    .framing = AdvisorsFraming(),
	    .commands = {Tell(k_Good, Action::Out, 0.2f), Tell(k_Evil, Action::Out, 0.0f),
	                 Tell(k_Good, Action::PointAtLand, 2.0f, {0.0f, 20.0f}),
	                 Tell(k_Evil, Action::PointOnScreen, 0.0f, {0.8f, 0.2f}),
	                 Tell(k_Good, Action::PlayAnim, 4.0f, {0.3f, 0.5f}, 20),
	                 Tell(k_Evil, Action::PlayAnim, 0.0f, {0.7f, 0.5f}, 24), Tell(k_Evil, Action::Feel, 3.0f, {}, 7)},
	});
	all.push_back({
	    .id = "advisors.appear_and_vanish",
	    .name = "The advisors appear and vanish in smoke",
	    .facet = Facet::Advisors,
	    .description = "Both advisors appear, as a help script brings them, and after five seconds vanish.",
	    .expected = "Each appears at once a quarter of the way in from its side, halfway down the screen, fading in out of "
	                "a puff of smoke, grey for the good advisor and dark red for the evil one, which spreads and fades in "
	                "about a second. After five seconds each fades out in another puff.",
	    .environment = {.dispenserGrid = false},
	    .framing = AdvisorsFraming(),
	    .commands = {Tell(k_Good, Action::Appear, 0.5f), Tell(k_Evil, Action::Appear, 0.0f), Tell(k_Good, Action::Vanish, 5.0f),
	                 Tell(k_Evil, Action::Vanish, 0.0f)},
	});
	// A hut close in front of the camera, boulders thrown at it from the player's hand until it is wrecked
	constexpr glm::vec2 k_Hut {0.0f, 10.0f};
	std::vector<ObjectSetup> objects {{.type = AbodeInfo::CelticHut, .offset = k_Hut}};
	std::vector<ThrowSetup> throws;
	for (size_t i = 0; i < 4; ++i)
	{
		const float x = static_cast<float>(i % 2) * 4.0f - 2.0f;
		objects.push_back({.type = MobileStaticInfo::Boulder2Chalk, .offset = k_Hut + glm::vec2 {x, -30.0f}});
		throws.push_back({
		    .object = objects.size() - 1,
		    .from = k_Hut + glm::vec2 {x, -30.0f},
		    .height = 4.0f,
		    .velocity = {0.0f, 4.0f, 20.0f},
		    .delaySeconds = 1.0f + static_cast<float>(i) * 1.5f,
		    .repeatSeconds = 6.0f,
		});
	}
	all.push_back({
	    .id = "advisors.guidance_alerts",
	    .name = "The advisors remark on a wrecked building",
	    .facet = Facet::Advisors,
	    .description = "Boulders are thrown from the player's hand at a hut in front of the camera, again and again, "
	                   "with every kind of the advisors' guidance taken as heard long ago, so that the first remark due "
	                   "is said at once rather than after its wait of minutes.",
	    .expected = "Once a blow leaves less than four tenths of the hut standing, an advisor flies in and says one of "
	                "the remarks on destroying a building, with its text in the dialogue box. No second remark follows "
	                "soon: every remark restarts the remarks' common wait.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {k_Hut - glm::vec2 {10.0f}, k_Hut + glm::vec2 {10.0f}},
	                .distance = 0.75f},
	    .objects = objects,
	    .commands = {{.kind = Kind::EndGuidanceWaits, .delaySeconds = 0.2f}},
	    .throws = throws,
	});
	// One thing of each kind in a row in front of the camera, for the Help key
	all.push_back({
	    .id = "advisors.help_key",
	    .name = "The Help key on one thing of each kind",
	    .facet = Facet::Advisors,
	    .description = "A row in front of the camera, from left to right: a villager of no town, a sheep, an oak, a "
	                   "Celtic hut, an Aztec statue, a rock, a food pile, a scroll and the player's tiger. The Help key "
	                   "is pressed once after two seconds; then put the hand over each, and over the bare ground and the "
	                   "sea, and press F1.",
	    .expected = "Each press has the advisors say the thing's help text in the dialogue box: the villager, belonging "
	                "to no town, gets one of the remarks about vagrants; the sheep, the oak, the hut, the statue, the "
	                "rock, the food pile (\"a food pile\") and the scroll their own descriptions; the player's tiger its "
	                "species' text. Over bare ground the text tells what the ground is made of (grass, earth, sand...); "
	                "over land at sea level, shallow water. A new press cuts short the one before. The debug bar's "
	                "consciences window shows the last answer.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-45.0f, 0.0f}, {45.0f, 20.0f}}, .distance = 0.8f},
	    .creatures = {{.species = CreatureType::Tiger, .offset = {40.0f, 10.0f}}},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {-40.0f, 10.0f}},
	                {.type = AnimalInfo::Sheep, .offset = {-30.0f, 10.0f}},
	                {.type = TreeInfo::Oak, .offset = {-20.0f, 10.0f}},
	                {.type = AbodeInfo::CelticHut, .offset = {-7.0f, 10.0f}},
	                {.type = FeatureInfo::AztcStatue, .offset = {6.0f, 10.0f}},
	                {.type = MobileStaticInfo::Rock, .offset = {15.0f, 10.0f}},
	                {.type = PotInfo::FoodPile, .offset = {22.0f, 10.0f}}},
	    .commands = {{.kind = Kind::PressKey,
	                  .delaySeconds = 2.0f,
	                  .value = static_cast<size_t>(input::BindableActionMap::HELP)}},
	    .fixtures = {.highlights = {{.info = ecs::script_highlight::Info::Bronze, .at = glm::vec2 {30.0f, 10.0f}}}},
	});
	// The good advisor points at a villager, who then dies: the turn's point sends a thing no longer available no more
	constexpr glm::vec2 k_PointedVillager {0.0f, 20.0f};
	constexpr testbed_land_timeline::ThingNear k_Villager {
	    .type = script::ObjectType::Villager, .point = k_PointedVillager, .radius = 3.0f};
	all.push_back({
	    .id = "advisors.point_at_dying_villager",
	    .name = "The good advisor points on at a villager that dies",
	    .facet = Facet::Advisors,
	    .description = "At noon, with the clock standing still, the good spirit comes out and, two seconds later, points "
	                   "at a villager standing 20 m north of the middle, as a script's SPIRIT_POINT_GAME_THING does. Two "
	                   "seconds later its point is logged; then the villager's health is brought to nothing (a shortcut "
	                   "of a script's or the player's killing), and the point is logged again a second, two and a half and "
	                   "four and a half seconds later.",
	    .expected = "Every readout says point mode 1: the spirit holds its arm towards the villager, and goes on pointing "
	                "at it as it dies and lies dead. The turn's point stops only at a thing no longer available, and a "
	                "dying villager is not one: its death leaves its final state DEAD, not DYING, as the game's does.",
	    .environment = {.hour = 12.0f, .clockRuns = false, .dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-15.0f, 10.0f}, {15.0f, 30.0f}}, .distance = 0.8f},
	    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = k_PointedVillager}},
	    .commands = {Spirit(Kind::SpiritOut, k_Good, 1.0f),
	                 {.kind = Kind::Advisor,
	                  .delaySeconds = 2.0f,
	                  .value = k_Good,
	                  .advisor = Action::PointAtThing,
	                  .thing = k_Villager},
	                 Tell(k_Good, Action::Report, 2.0f),
	                 {.kind = Kind::ScriptSetHealth, .delaySeconds = 0.5f, .amount = 0.0f, .thing = k_Villager},
	                 Tell(k_Good, Action::Report, 1.0f),
	                 Tell(k_Good, Action::Report, 1.5f),
	                 Tell(k_Good, Action::Report, 2.0f),
	                 Spirit(Kind::SpiritHome, k_Good, 3.0f)},
	});
	{
		std::vector<Command> commands {{.kind = Kind::SetPhase, .creature = 0, .delaySeconds = 0.5f, .value = k_HelpStage}};
		for (int sighting = 0; sighting < k_Sightings; ++sighting)
		{
			commands.push_back(
			    {.kind = Kind::SeeMiracle, .creature = 0, .delaySeconds = k_SightingSeconds, .value = k_ShownMiracle});
		}
		all.push_back({
		    .id = "advisors.creature_help",
		    .name = "The good advisor tells of the creature learning a miracle",
		    .facet = Facet::Advisors,
		    .description = "The player's tiger, fully grown up, is shown the fireball miracle every six seconds, "
		                   "thirty-eight times, as if it watched the player cast it. The Consciences window's Creature "
		                   "help section lists what the help told.",
		    .expected = "Once three quarters of the way to learning it, the good advisor says the miracle's \"nearly "
		                "learnt\" text, pointing at the creature; once it has learnt it, its \"learnt\" text, once. The "
		                "sightings after it within a minute are let go without a word; one a minute or more after it is "
		                "told again.",
		    .framing = {.shot = Shot::Follow, .distance = 1.2f},
		    .creatures = {{.species = CreatureType::Tiger}},
		    .commands = std::move(commands),
		});
	}
	all.push_back({
	    .id = "advisors.creature_help_hold",
	    .name = "Held by the hand, the creature shows what it wants and the good advisor says it",
	    .facet = Facet::Advisors,
	    .description = "The player's tiger, fully grown up, is taken hold of by the player's hand as the hand's own "
	                   "pick of a creature does, held for eight seconds, then let go. The creature window's Recent "
	                   "actions show it is held; the Consciences window's Creature help section lists what the help "
	                   "told.",
	    .expected = "Taken hold of, the tiger turns to face the camera. While held its mind stands still. Once it has "
	                "stopped turning and its body is free it plays the show action of one desire (the one behind what it "
	                "did lately, else its plan's, if that desire has a way of being shown), once, and the good advisor "
	                "tells of its current desire although the hand is on it. Let go, its mind goes on.",
	    .framing = {.shot = Shot::Follow, .distance = 1.2f},
	    .creatures = {{.species = CreatureType::Tiger}},
	    .commands = {{.kind = Kind::HandGrab, .creature = 0, .delaySeconds = 1.0f},
	                 {.kind = Kind::HandLetGo, .creature = 0, .delaySeconds = 8.0f}},
	});
	{
		using creature_desires::Desire;
		constexpr size_t k_Ogre = 13; // the species as the scripts number it
		constexpr size_t k_FleeFromObject = 0;
		all.push_back({
		    .id = "story.guide_and_ogre",
		    .name = "The guide and Ogre natives, as the first land's scripts call them",
		    .facet = Facet::Mind,
		    .description = "As the first land's CreateGuideCreature and CreatureGuardian do, through the natives: the "
		                   "guide (a sheep twice as big) makes a reaction to run from and is set to speed 40.5; an Ogre is "
		                   "made from the player's tiger at 1.2 times its size, with every desire off, then hunger and "
		                   "anger on, wanted 0.1 and 0.05 and no more. A villager and a sheep stand near the guide. The "
		                   "log says what each native gave; the creature window shows the Ogre's desires.",
		    .expected = "The guide's speed share is 1 (40.5 kept to all of its top speed) and its scale 2. The Ogre is made "
		                "for the first player with no creature, 1.2 times the tiger's size and strength, standing on the "
		                "ground; only hunger and anger are on, at 0.1 and 0.05, no higher. The villager and the sheep near "
		                "the guide run from it. Not checked in game in raffclar's port either: whether the Ogre then picks "
		                "a fight and feeds as the first land shows; record what it does.",
		    .framing = {.shot = Shot::Follow, .distance = 1.6f},
		    .creatures = {{.species = CreatureType::Tiger, .offset = {20.0f, 0.0f}},
		                  {.label = "guide", .species = CreatureType::Sheep, .offset = {-20.0f, 0.0f}, .size = 2.0f}},
		    .objects = {{.type = VillagerInfo::CelticFarmerMale, .offset = {-15.0f, 8.0f}},
		                {.type = AnimalInfo::Sheep, .offset = {-12.0f, -8.0f}}},
		    .commands = {{.kind = Kind::ScriptReaction, .creature = 1, .delaySeconds = 1.0f, .value = k_FleeFromObject},
		                 {.kind = Kind::ScriptSpeed, .creature = 1, .delaySeconds = 0.5f, .amount = 40.5f},
		                 {.kind = Kind::ScriptCreateFromCreature,
		                  .creature = 0,
		                  .delaySeconds = 1.0f,
		                  .point = {40.0f, 20.0f},
		                  .value = k_Ogre,
		                  .amount = 1.2f},
		                 {.kind = Kind::ScriptDesiresOff, .creature = 0, .delaySeconds = 0.5f},
		                 {.kind = Kind::ScriptDesire,
		                  .creature = 0,
		                  .delaySeconds = 0.5f,
		                  .value = static_cast<size_t>(Desire::Hunger),
		                  .amount = 0.1f},
		                 {.kind = Kind::ScriptDesire,
		                  .creature = 0,
		                  .delaySeconds = 0.5f,
		                  .value = static_cast<size_t>(Desire::Anger),
		                  .amount = 0.05f}},
		});
	}
}
