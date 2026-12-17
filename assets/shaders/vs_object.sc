#if defined(USE_INSTANCING) && defined(USE_MORPH)
$input a_position, a_texcoord0, a_normal, a_indices, a_tangent, a_bitangent, a_texcoord1, a_texcoord2, a_color1, a_weight, i_data0, i_data1, i_data2, i_data3, i_data4
#elif defined(USE_INSTANCING)
$input a_position, a_texcoord0, a_normal, a_indices, i_data0, i_data1, i_data2, i_data3, i_data4
#else
$input a_position, a_texcoord0, a_normal, a_indices
#endif // USE_INSTANCING
#ifdef USE_ENVIRONMENT
$output v_position, v_texcoord0, v_color0, v_snow, v_snowLight, v_environment
#else
$output v_position, v_texcoord0, v_color0, v_snow, v_snowLight
#endif // USE_ENVIRONMENT

// The static variants define 1: every draw copies the whole u_model array into the backend's per-frame uniform
// scratch buffer (8 MB with Vulkan), so 128 bones for every static mesh overflowed it on the bigger maps
#ifndef BGFX_CONFIG_MAX_BONES
#if BGFX_SHADER_LANGUAGE_HLSL == 3
#define BGFX_CONFIG_MAX_BONES 48
#else
#define BGFX_CONFIG_MAX_BONES 128
#endif
#endif

#include <bgfx_shader.sh>

#ifdef USE_HEIGHT_MAP
// LandAltitude and LandMelting: the GPU side of src/3D/LandMorph.h
#include "land_altitude.sh"
// Where a model moved off the place it was made on is melted (land_morph::MeltPlace); zero axes: where it stands
uniform vec4 u_meltAxes;
uniform vec4 u_meltOrigin;
#endif // USE_HEIGHT_MAP

#ifdef USE_INSTANCING
// ModelLightI / ModelLightFactor / ModelLightDiffuse / ModelLightLocal and u_modelLight: the GPU side of
// src/Graphics/ModelLight.h (the original's one light and its ambient = 90)
#include "model_light.sh"
// MultiplyShift8 / AddSaturated / UnpackRgb24: the GPU side of src/Graphics/ArgbColour.h (LH3DColor's byte arithmetic
// and the instance's colour column)
#include "argb_colour.sh"

// Model lighting of the original (the land light, then the model light): the object takes the landscape light of the ground it
// stands on, table[cell luminosity] interpolated bilinearly over the 4 cells around its origin, and the cells' colour
// as specular; each vertex is then lit by the renderer's one point light with the integer rule of model_light.sh.
SAMPLER2D(s_landLightTable, 3); // landscape light table, 256x1
SAMPLER2D(s_landCells, 4);      // this frame's cells (land_light::Texels): rgb = the colour as a D3DCOLOR, a = luminosity
#include "land_light.sh"
#include "haze.sh"
// SnowObjectLevel, SnowLevelSeeThroughHeart, SnowShown, SnowUv, SnowColour and u_snow: the snow lying under the object
// (src/3D/SnowCover.h)
#include "snow.sh"
uniform vec4 u_objectLight; // x > 0: light like the original, y: colour boost (the hand: x1.5, as the original's hand),
                            // w: the draw's land light (land_light::DrawLightField): 1 = no distance haze (the hand)
                            // + 2 x the mesh's land_light::ObjectMode + 8 = no haze for that mode
uniform vec4 u_window;      // x > 0: a window submesh (L3D isWindow), lit at night by the instance (the house's draw)
                            // y: 1 = the cap of a partly built building (unlit, three quarters of the object's colour)
                            // z: 1 + the flow's cell for the glow over a hand holding a miracle, else 0
                            // w: 1 = the primitive takes the object's texture offset
// A special light's primitive, as the cone of light out of an opened reward chest (src/Graphics/SpecialLight.h):
// x 1 + its colour's rgb (0 for any other primitive), y the bone its solid vertices are on (all others are clear), zw the
// cosine and sine of its texture's turn. Not lit: its colour takes the place of the land's light, the model light and
// the haze's dimming; the specular (the land's colour and the haze) is still added
uniform vec4 u_specialLight;
// w 1: the place the model takes its land light, distance haze and snow from (land_light::LandLightOrigin), the hand's,
// whose rows carry no place; w 0: its row's own place
uniform vec4 u_landLightOrigin;
// The wind's lean of each of the trees' 16 slots this frame, four a vector (src/Graphics/TreeSway.h): an upright tree
// drawn in the map names its slot + 1 in i_data2.w and keeps its up axis unswayed, which is leant here
uniform vec4 u_treeLean[4];

#endif // USE_INSTANCING
#ifdef USE_MORPH
// A creature's body: how far it is pulled towards its evil or good, thin or fat and weak or strong mesh, whose
// positions and normals come in the second to fourth vertex streams (vs_object_morph_instanced.sc)
uniform vec4 u_morphWeights;
// x: 1 to blend the vertices at the seams towards their partners, y: how many vertices each blend source has
uniform vec4 u_vertexBlend;
// Row 0: every vertex's position and bone, of the base mesh and of the mesh each axis pulls towards, a texel each. Row 1
// of the base's: for a vertex that moves, the vertex it moves towards and how far (L3DSubMesh::GetBlendSource)
SAMPLER2D(s_blendBase, 2);
SAMPLER2D(s_blendEvilGood, 7);
SAMPLER2D(s_blendThinFat, 8);
SAMPLER2D(s_blendWeakStrong, 9);
#endif // USE_MORPH
#ifdef USE_BONE_PALETTE
#ifndef USE_INSTANCING
#error the bone palette is read by instanced draws only
#endif // USE_INSTANCING
// The posed villagers' and animals' bones of the frame, four texels a bone (the columns of its matrix, as the uniforms
// hold them) in rows of BONE_PALETTE_WIDTH texels (graphics::bone_palette); an instance's bones start at the w of its
// third column. x: the bones of the program the mesh would be drawn with otherwise, which the bone index is clamped to
#define BONE_PALETTE_WIDTH 1024u
uniform vec4 u_bonePalette;
SAMPLER2D(s_bonePalette, 2);

vec4 PaletteTexel(uint texel)
{
	return texelFetch(s_bonePalette, ivec2(int(texel % BONE_PALETTE_WIDTH), int(texel / BONE_PALETTE_WIDTH)), 0);
}

mat4 PaletteBone(uint bone)
{
	uint texel = bone * 4u;
	return mtxFromCols(PaletteTexel(texel), PaletteTexel(texel + 1u), PaletteTexel(texel + 2u), PaletteTexel(texel + 3u));
}
#endif // USE_BONE_PALETTE
// u_objectClip and SeaUnmirror (y: drawn back unmirrored in the reflection target): the GPU side of
// src/Graphics/SeaPass.h, in both branches (the sky writes 0)
#include "sea_plane.sh"
#ifdef USE_DRAW_CAMERA
// A model drawn with a camera of its own in the world's view, the gesture icons' models: that camera's view and
// projection, and the pixels every vertex is then moved by on the screen, each held on the screen (x 0 to the width
// less one, y 0 to the height less one), as the original's triangle draw moves them while its screen offset is set
uniform mat4 u_drawViewProj;
uniform vec4 u_drawScreenOffset; // xy: the pixels, y down the screen
#endif // USE_DRAW_CAMERA
#ifdef USE_ADVISOR_PUPILS
// The advisors' eyes, off until a program defines USE_ADVISOR_PUPILS. Each eye's pupil: x its bone, yz how far its
// texture moves across and down with the vertices, w 1 when the face has set them
uniform vec4 u_advisorPupil0;
uniform vec4 u_advisorPupil1;
// xy: the pupils' texture centre, z: 1 when their down runs along the eye's z rather than its y
uniform vec4 u_advisorPupilCentre;
#endif // USE_ADVISOR_PUPILS

void main()
{
#if defined(USE_INSTANCING) && !defined(USE_BONE_PALETTE)
	// A swaying tree's up axis, leant before anything reads the instance's axes (tree_sway::RowMatrix, the same multiply
	// the CPU made): x 0, z its scale y x its slot's lean. Every other row as it is
	vec4 swayedAxis1 = i_data1;
	if (i_data2.w > 0.5f)
	{
		// (in floats: the lane's slot is a whole number, its four and its place in them without an integer divide)
		float slot = floor(i_data2.w - 0.5f);
		float group = floor(slot * 0.25f);
		float place = slot - group * 4.0f;
		vec4 four = u_treeLean[int(group)];
		float lean = place < 0.5f ? four.x : (place < 1.5f ? four.y : (place < 2.5f ? four.z : four.w));
		swayedAxis1.x = 0.0f;
		swayedAxis1.z = i_data1.y * lean;
	}
#define i_data1 swayedAxis1
#endif // USE_INSTANCING && !USE_BONE_PALETTE
	// Unpack
#if BGFX_SHADER_LANGUAGE_HLSL > 300 || BGFX_SHADER_LANGUAGE_PSSL || BGFX_SHADER_LANGUAGE_SPIRV
	uint modelIndex = uint(max(0, asint(a_indices.x)));
#else
	uint modelIndex = uint(max(0, a_indices.x));
#endif
#ifdef USE_BONE_PALETTE
	modelIndex = min(modelIndex, uint(u_bonePalette.x) - 1u);
	// The vertex's bone, from the instance's own bones in the palette, which start where its matrix says
	mat4 paletteBone = PaletteBone(uint(i_data2.w + 0.5f) + modelIndex);
#define BONE paletteBone
#else
	modelIndex = min(modelIndex, uint(BGFX_CONFIG_MAX_BONES - 1));
#define BONE u_model[modelIndex]
#endif // USE_BONE_PALETTE

#ifdef USE_MORPH
	// The base mesh moved towards each mesh by its weight, its normal alike and made unit length again
	vec3 morphPosition = a_position.xyz + u_morphWeights.x * (a_tangent - a_position.xyz) +
	                     u_morphWeights.y * (a_texcoord1 - a_position.xyz) + u_morphWeights.z * (a_color1.xyz - a_position.xyz);
	vec3 morphNormal = normalize(a_normal.xyz + u_morphWeights.x * (a_bitangent - a_normal.xyz) +
	                             u_morphWeights.y * (a_texcoord2 - a_normal.xyz) +
	                             u_morphWeights.z * (a_weight.xyz - a_normal.xyz));
#define VERTEX_POSITION morphPosition
#define VERTEX_NORMAL morphNormal
#else
// Every other mesh: the names expand to the attributes themselves, so its shaders are the same as before
#define VERTEX_POSITION a_position.xyz
#define VERTEX_NORMAL a_normal.xyz
#endif // USE_MORPH

	v_position = mul(BONE, vec4(VERTEX_POSITION, 1.0f));
	// Normals follow the bone / model rotation and then the instance rotation (uniform scales only, renormalised)
	vec3 normal = mul(BONE, vec4(VERTEX_NORMAL, 0.0f)).xyz;

#ifdef USE_INSTANCING
	// The w of the first column carries 1 - opacity for fading meshes (0 for the others).
	float fade = i_data0.w;
	mat4 model;
	model[0] = vec4(i_data0.xyz, 0.0f);
	model[1] = vec4(i_data1.xyz, 0.0f);
	model[2] = vec4(i_data2.xyz, 0.0f);
	model[3] = vec4(i_data3.xyz, 1.0f);
	// A sea draw of a burnt tree takes its whole width back across x and z (sea_pass::WidthBack in u_objectClip.z)
	if (u_objectClip.z > 0.0f)
	{
		model[0].xyz *= u_objectClip.z;
		model[2].xyz *= u_objectClip.z;
	}
	// The fifth column, the object's colour fields (argb_colour::PackInstance*, src/Graphics/ArgbColour.h), each
	// an rgb 0xRRGGBB below 2^24:
	// x, the object colour: 0 the land light alone; < 0: -1 - a tint t that multiplies the land light (the fields,
	// the white tint 0xFFFFFFFF, the poison, the charring grey; or the trees' own, see w); > 0: 1 + the colour set
	// directly instead of the land light (the power-up bands, the PSys mesh atoms)
	// y, the specular: 8 bits a channel (a living's own, the poison's, the fire's glow, the bands' 0x141414)
	// z: 0, or 1 + the house's window colour at night
	// w, flags: + 1 the tint after the haze (the trees: the haze, then their brightness), + 2 not shaded by the model
	// light (the trees, dead trees and big forests), + 4 x the row's own land light (land_light::RowLightCode, 0 = the
	// draw's)
	vec3 drawColour = i_data4.x < -0.5f ? UnpackRgb24(-i_data4.x - 1.0f) : vec3_splat(-1.0f);
	bool setColour = i_data4.x > 0.5f;
	vec3 setColour255 = setColour ? UnpackRgb24(i_data4.x - 1.0f) : vec3_splat(0.0f);
	vec3 objectSpecular255 = UnpackRgb24(i_data4.y);
	// w: the flags, then the row's own land light (4 bits), then the snow it carries
	float rowSnow = floor(i_data4.w / 64.0f);
	float rowLightAndFlags = i_data4.w - rowSnow * 64.0f;
	float rowLight = floor(rowLightAndFlags / 4.0f);
	float rowFlags = rowLightAndFlags - rowLight * 4.0f;
	bool unlit = rowFlags > 1.5f;
	bool tintAfterHaze = rowFlags - (unlit ? 2.0f : 0.0f) > 0.5f;
	bool windowLit = i_data4.z > 0.5f;
	// where its land light, haze and snow are taken from
	vec3 lightPlace = u_landLightOrigin.w > 0.5f ? u_landLightOrigin.xyz : i_data3.xyz;
	vec3 windowColour = windowLit ? UnpackRgb24(i_data4.z - 1.0f) / 255.0f : vec3_splat(0.0f);

#ifdef USE_HEIGHT_MAP
	// the vertex in the model's space, where a moved model's melting is taken from
	vec3 meltVertex = v_position.xyz;
#endif // USE_HEIGHT_MAP
	v_position = instMul(model, v_position);
	normal = instMul(model, vec4(normal, 0.0f)).xyz;
#ifdef USE_MORPH
	// At the seams, the vertex moves part of the way to where its partner, blended between the meshes as the body is and
	// placed by its own bone, is drawn: placed + (partner - placed) x weight. Only the position moves: the light stays
	// the vertex's own. The second index is the vertex's own where it is blended, else -1
#if BGFX_SHADER_LANGUAGE_HLSL > 300 || BGFX_SHADER_LANGUAGE_PSSL || BGFX_SHADER_LANGUAGE_SPIRV
	float blendSelf = float(asint(a_indices.y));
#else
	float blendSelf = a_indices.y;
#endif
	if (u_vertexBlend.x > 0.5f && blendSelf >= 0.0f)
	{
		vec4 blend = texture2DLod(s_blendBase, vec2((blendSelf + 0.5f) / u_vertexBlend.y, 0.75f), 0.0f);
		vec2 partnerUv = vec2((blend.x + 0.5f) / u_vertexBlend.y, 0.25f);
		vec4 partnerBase = texture2DLod(s_blendBase, partnerUv, 0.0f);
		vec3 partnerPosition = partnerBase.xyz +
		                       u_morphWeights.x * (texture2DLod(s_blendEvilGood, partnerUv, 0.0f).xyz - partnerBase.xyz) +
		                       u_morphWeights.y * (texture2DLod(s_blendThinFat, partnerUv, 0.0f).xyz - partnerBase.xyz) +
		                       u_morphWeights.z * (texture2DLod(s_blendWeakStrong, partnerUv, 0.0f).xyz - partnerBase.xyz);
		uint partnerBone = min(uint(max(0.0f, partnerBase.w + 0.5f)), uint(BGFX_CONFIG_MAX_BONES - 1));
		vec3 partnerWorld = instMul(model, mul(u_model[partnerBone], vec4(partnerPosition, 1.0f))).xyz;
		v_position.xyz = v_position.xyz + (partnerWorld - v_position.xyz) * blend.y;
	}
#endif // USE_MORPH

	// The one light of the original in the space the vertex lives in, for the model light branches below (the inverse
	// object matrix for the rigid meshes; the boned path inverts each bone matrix over the
	// light already in camera space, which is the light per bone only if those matrices go from the bone to
	// the camera, so that the camera cancels out (inferred)). It is taken from the ORIGIN of the bone (or of the object)
	// and meets the raw local normal, so a non-uniform scale (a tree's sway, a field's shear) gives the light of the
	// original and not that of a rotated normal. The axes come out of mul / instMul instead of u_model[i][k]: with HLSL
	// that indexes a row of the maths matrix, not the axis, because bgfx packs its matrices column major (the compiler
	// folds the unit vectors away). Only the vertex-lit cases need it: mode 1 and the PSys mesh atoms of modes 1 and 3;
	// the cut (mode 4) takes its own light below.
	vec3 lightLocal = vec3_splat(0.0f);
	if (u_objectLight.x > 0.0f &&
	    (u_objectLight.x < 1.5f || (u_objectLight.x > 2.5f && u_objectLight.x < 3.5f && setColour)))
	{
		vec3 lightAxisX = instMul(model, vec4(mul(BONE, vec4(1.0f, 0.0f, 0.0f, 0.0f)).xyz, 0.0f)).xyz;
		vec3 lightAxisY = instMul(model, vec4(mul(BONE, vec4(0.0f, 1.0f, 0.0f, 0.0f)).xyz, 0.0f)).xyz;
		vec3 lightAxisZ = instMul(model, vec4(mul(BONE, vec4(0.0f, 0.0f, 1.0f, 0.0f)).xyz, 0.0f)).xyz;
		vec3 lightOrigin = instMul(model, mul(BONE, vec4(0.0f, 0.0f, 0.0f, 1.0f))).xyz;
		lightLocal = ModelLightLocal(lightAxisX, lightAxisY, lightAxisZ, lightOrigin, u_modelLight.xyz);
	}
	float lightAmbient = u_modelLight.w;
#endif // USE_INSTANCING
	// The snow on it: where its texture is read, how much of it shows of 255, and the light it is drawn in. None without
	// snow, nor for anything but an instance lit like the original (u_snow.x is 0 then)
	v_snow = vec4_splat(0.0f);
	v_snowLight = vec3_splat(0.0f);
	// Where the snow texture is read from: the vertex's own position and normal, as the original's primitive draws
	// them (a morphing object's below)
	vec3 snowPosition = VERTEX_POSITION;
	vec3 snowNormal = VERTEX_NORMAL;

#ifdef USE_HEIGHT_MAP
	// Morphing with the land (the melting, land_altitude.sh): every vertex is raised along the
	// object's local Y by the land's height under it minus the height under the object's origin
#ifdef USE_INSTANCING
	// The snow of a morphing object is read from its vertex moved up by the melting in the model's units, with its
	// normal turned by the object's axes made unit length (the original's snow draw with the vertical translation)
	// a model moved off the place it was made on (u_meltAxes not zero) is melted as it was there
	bool meltMoved = u_meltAxes.x != 0.0f || u_meltAxes.y != 0.0f || u_meltAxes.z != 0.0f || u_meltAxes.w != 0.0f;
	float meltDelta = meltMoved ? LandMeltDeltaAt(meltVertex, u_meltAxes, u_meltOrigin)
	                            : LandAltitude(v_position.xz) - LandAltitude(i_data3.xz);
	snowPosition.y += meltDelta * (1.0f / length(i_data0.xyz));
	snowNormal = snowNormal.x * normalize(i_data0.xyz) + snowNormal.y * normalize(i_data1.xyz) +
	             snowNormal.z * normalize(i_data2.xyz);
	// (the scale: column 0 is the rotation x the uniform scale; the field and tree sway only touch column 1)
	v_position.xyz = LandMeltingBy(v_position.xyz, meltDelta, i_data1.xyz, length(i_data0.xyz));
#else
	v_position.xyz = LandMelting(v_position.xyz, u_model[modelIndex][3].xz, u_model[modelIndex][1].xyz,
	                             length(u_model[modelIndex][0].xyz));
#endif // USE_INSTANCING
#endif // USE_HEIGHT_MAP

	v_texcoord0 = vec4(a_texcoord0, 0.0f, 0.0f);
#ifdef USE_INSTANCING
	// The glow over a hand holding a miracle (u_window.z = 1 + the cell, graphics::HandGlowWindowZ): every vertex's
	// texture point shrunk to an eighth and moved into the cell of the flow's sheet, 8 cells across
	if (u_window.z > 0.5f)
	{
		float glowCell = u_window.z - 1.0f;
		float glowRow = floor(glowCell / 8.0f);
		v_texcoord0.xy = a_texcoord0 * 0.125f + vec2(glowCell - glowRow * 8.0f, glowRow) * 0.125f;
	}
	// The w of the second column carries the object's texture offset (components::UvScroll, SetUVOffset): V (food piles,
	// the Land 3 waterfall) + 4 x U in 1/256 steps (the one-shot orbs' 4x4 animation, the PSys AnimTextured meshes),
	// added (U and V) only to the primitives whose material lacks the flag bit 0x10 (u_window.w,
	// as the original's triangle draw). V may be -2..2: the waterfall's is -1..0 (frac of a decreasing V), the piles'
	// and orbs' 0..1
	float uSteps = floor((i_data1.w + 2.0f) / 4.0f);
	v_texcoord0.x += uSteps / 256.0f * u_window.w;
	v_texcoord0.y += (i_data1.w - uSteps * 4.0f) * u_window.w;
#endif // USE_INSTANCING
#ifdef USE_ADVISOR_PUPILS
	// The pupils' texture moves over the eyes' vertices, read off where they are on their eye
	float boneIndex = float(modelIndex);
	vec4 pupil = boneIndex == u_advisorPupil0.x ? u_advisorPupil0
	                                            : (boneIndex == u_advisorPupil1.x ? u_advisorPupil1 : vec4_splat(0.0f));
	if (pupil.w > 0.5f && (boneIndex == u_advisorPupil0.x || boneIndex == u_advisorPupil1.x))
	{
		float down = u_advisorPupilCentre.z > 0.5f ? a_position.z : a_position.y;
		v_texcoord0.xy = vec2((a_position.x * 10.0f) * pupil.y + u_advisorPupilCentre.x,
		                      (down * 10.0f) * pupil.z + u_advisorPupilCentre.y);
	}
#endif // USE_ADVISOR_PUPILS
	vec3 specular = vec3_splat(0.0f);
#ifdef USE_INSTANCING
	vec3 objectColour = vec3_splat(1.0f);
	if (u_objectLight.x > 3.5f)
	{
		// Cut by the sea plane (per vertex): the same model light rule with the
		// light in the OBJECT's space: both callers set it once from the object's
		// matrix (static and animated alike), and the cut reads it in both its branches (rigid
		// and boned), using the bone matrices only for the positions. So a boned
		// mesh is lit with the object's light, not per bone: the instance matrix alone, without u_model. rgb =
		// colour.rgb (the object's set colour, u_objectLight.z) x f >> 8, no land light, no haze, + the
		// object's specular (u_objectLight.w, sea_pass::SeaDraw::specular). z < 0: each instance's own
		// colour / specular from the fifth column (sea_pass::CutAtoms: the PSys mesh atoms' draw data colours, set by
		// the colour setter before the cut draw)
		bool cutOwnColour = u_objectLight.z < -0.5f;
		vec3 cutLight = ModelLightLocal(i_data0.xyz, i_data1.xyz, i_data2.xyz, i_data3.xyz, u_modelLight.xyz);
		vec3 cutColour = cutOwnColour ? setColour255 : UnpackRgb24(u_objectLight.z);
		float cutFactor = ModelLightFactor(ModelLightI(VERTEX_NORMAL, cutLight, false), lightAmbient);
		objectColour = ModelLightDiffuse(cutColour, cutFactor) / 255.0f;
		specular = (cutOwnColour ? objectSpecular255 : UnpackRgb24(u_objectLight.w)) / 255.0f;
	}
	else if (u_objectLight.x > 1.5f && u_objectLight.x < 2.5f)
	{
		// The underwater draw in a constant colour (sea_pass::SeaLight::Constant): the object colour packed
		// r 65536 + g 256 + b (the hand's 0xA0A0A0, the boat's 0x303070), no vertex light, + the object's specular (w)
		objectColour = UnpackRgb24(u_objectLight.z) / 255.0f;
		specular = UnpackRgb24(u_objectLight.w) / 255.0f;
	}
	else if (u_objectLight.x > 0.0f)
	{
		// The land light at the origin by the row's mode (land_light.sh, land_light::ObjectMode): bilinear,
		// cell >> 8, the cell alone, table[255] alone (the dove writes only its colour;
		// (inferred) its specular left at 0, nothing in the dove's draw sets it). The row's own mode and haze, else
		// the draw's; no haze at all when the draw has none (land_light::ResolveObjectLight)
		bool modeHazeOff = u_objectLight.w > 7.5f;
		float drawLight = u_objectLight.w - (modeHazeOff ? 8.0f : 0.0f);
		float landMode = floor(drawLight / 2.0f);
		bool drawHazeOff = drawLight - landMode * 2.0f > 0.5f;
		if (rowLight > 0.5f)
		{
			float rowCode = rowLight - 1.0f;
			landMode = floor(rowCode / 2.0f);
			modeHazeOff = rowCode - landMode * 2.0f > 0.5f;
		}
		bool hazeOff = drawHazeOff || modeHazeOff;
		vec3 landSpecular = vec3_splat(0.0f);
		vec3 landDiffuse = LandLightFull();
		if (landMode < 0.5f)
		{
			landDiffuse = LandLightBilinear(lightPlace.xz, landSpecular);
		}
		else if (landMode < 1.5f)
		{
			landDiffuse = LandLightCellShift(lightPlace.xz, landSpecular);
		}
		else if (landMode < 2.5f)
		{
			landDiffuse = LandLightCell(lightPlace.xz, landSpecular);
		}
		objectColour = landDiffuse / 255.0f;
		// + the object's own specular, per channel with saturation (before the haze)
		specular = AddSaturated(landSpecular, objectSpecular255) / 255.0f;
		objectColour = min(objectColour * u_objectLight.y, vec3_splat(1.0f));
		// the tint multiplies the land light byte by byte, (c t) >> 8: the white
		// 0xFFFFFFFF takes 1 off each channel
		if (drawColour.r >= 0.0f && !tintAfterHaze)
		{
			objectColour = MultiplyShift8(floor(objectColour * 255.0f + 0.5f), drawColour) / 255.0f;
		}
		// x = 3: only that colour and specular, as the land light leaves them in the object for
		// the underwater draw (reflections: no haze, no vertex lighting)
		if (u_objectLight.x < 2.5f)
		{
		// Distance haze once per object at its origin (haze.sh): none with the key off or closer than near;
		// otherwise the colour (c f) >> 8 per byte, the specular + the rounded haze colour, saturated
		float originDepth = mul(u_view, vec4(lightPlace, 1.0f)).z;
		if (u_haze.w > 0.0f && !hazeOff && !(originDepth < u_haze.x))
		{
			float hazeT = HazeT(originDepth);
			objectColour = ApplyHazeDiffuse(floor(objectColour * 255.0f + 0.5f), HazeFactor(hazeT)) / 255.0f;
			specular = HazeAddSaturated(floor(specular * 255.0f + 0.5f), HazeColour(hazeT)) / 255.0f;
		}
		}
		// The trees' tint, the same (c t) >> 8 over the hazed colour; the
		// specular is left as the haze made it
		if (drawColour.r >= 0.0f && tintAfterHaze)
		{
			objectColour = MultiplyShift8(floor(objectColour * 255.0f + 0.5f), drawColour) / 255.0f;
		}
		if (u_objectLight.x < 2.5f)
		{
			// The vertex light (model_light.sh) over the object's byte colour, so it is at most 254/256. An unlit
			// object keeps its colour as it is; its snow is still lit by the model light (how the game lights it is not
			// known)
			// The hand's body is posed as the original's animated models are, so it takes their own rule and no
			// ambient (u_window.z < 0)
			float factor = u_window.z < -0.5f ? AnimatedLightIntensity(VERTEX_NORMAL, lightLocal)
			                                  : ModelLightFactor(ModelLightI(VERTEX_NORMAL, lightLocal, false), lightAmbient);
			// The snow lying under the object's origin shows on it by how deep it lies, lit as the object is from its
			// colour turned towards the green
			if (u_snow.x > 0.5f && u_objectLight.x < 1.5f && !setColour)
			{
				// the level the row carries (the snow that came on it as it was drawn in the map, ecs::snow_levels), else
				// the snow under its place at once
				float snowLevel = rowSnow > 0.5f ? rowSnow - 1.0f : SnowObjectLevel(lightPlace.xz, 255.0f, 255.0f);
				// a see-through heart's thins with its drawn alpha, carried below zero in the window's slot
				if (i_data4.z < -0.5f)
				{
					snowLevel = SnowLevelSeeThroughHeart(snowLevel, -i_data4.z - 1.0f);
				}
				snowLevel = SnowShown(snowLevel);
				if (snowLevel > 0.0f)
				{
					v_snow = vec4(SnowUv(snowPosition, snowNormal), snowLevel / 255.0f, 0.0f);
					v_snowLight = ModelLightDiffuse(SnowColour(floor(objectColour * 255.0f + 0.5f)), factor) / 255.0f;
				}
			}
			// The cap of a partly built building is not lit either: it takes three quarters of the object's colour,
			// (c 3) >> 2 a channel (partial_build_cap::CapColour)
			if (u_window.y > 0.5f)
			{
				objectColour = ScaleShift8(floor(objectColour * 255.0f + 0.5f), 192.0f) / 255.0f;
			}
			else if (!unlit)
			{
				objectColour = ModelLightDiffuse(floor(objectColour * 255.0f + 0.5f), factor) / 255.0f;
			}
		}
		// Windows at night: unlit, the flat window colour instead of the land light, the specular kept
		if (u_window.x > 0.0f && windowLit)
		{
			objectColour = windowColour;
		}
	}
	// The colour set directly on the object (colour and specular) instead of the land light
	// and without the object haze: a PSys mesh atom's draw data colour (the atom's own draw,
	// Particles/Creators/Mesh.h) and the power-up bands (components::ObjectColour). The model light stays: the object is an
	// object that draws like every other model, with the same model light (inferred: the draw that follows
	// the atom's draw is not read yet). Not in the cut (mode 4), which lights that colour itself
	if (setColour && u_objectLight.x > 0.0f && (u_objectLight.x < 1.5f || (u_objectLight.x > 2.5f && u_objectLight.x < 3.5f)))
	{
		objectColour = setColour255 / 255.0f;
		// An unlit object (a SuperVillager's eyes) draws the colour set on it as it is, without the model light
		if (!unlit)
		{
#ifdef USE_ANIMATED_OBJECT_LIGHT
			// The advisors' bodies are animated objects, which take their own light rule and no ambient
			float factor = AnimatedLightIntensity(VERTEX_NORMAL, lightLocal);
#else
			// So is the hand drawn again as the glow over it (u_window.z > 0)
			float factor = u_window.z > 0.5f ? AnimatedLightIntensity(VERTEX_NORMAL, lightLocal)
			                                 : ModelLightFactor(ModelLightI(VERTEX_NORMAL, lightLocal, false), lightAmbient);
#endif // USE_ANIMATED_OBJECT_LIGHT
			objectColour = ModelLightDiffuse(setColour255, factor) / 255.0f;
		}
		specular = objectSpecular255 / 255.0f;
	}
	float opacity = 1.0f - fade;
	if (u_objectLight.x > 3.5f)
	{
		opacity *= u_objectLight.y; // A = colour A, as in the cut
	}
	if (u_specialLight.x > 0.5f)
	{
		objectColour = UnpackRgb24(u_specialLight.x - 1.0f) / 255.0f;
		opacity = float(modelIndex) == u_specialLight.y ? 1.0f : 0.0f;
		// the texture turned about its middle, mirrored top to bottom
		vec2 fromMiddle = a_texcoord0 - 0.5f;
		v_texcoord0.xy = vec2(fromMiddle.x * u_specialLight.z + fromMiddle.y * u_specialLight.w,
		                      fromMiddle.x * u_specialLight.w - fromMiddle.y * u_specialLight.z) +
		                 0.5f;
	}
	v_color0 = vec4(objectColour, opacity);
#else
	v_color0 = vec4(1.0f, 1.0f, 1.0f, 1.0f);
#endif // USE_INSTANCING
	// The specular colour rides in the unused texcoord z/w and position w: vs_object is shared with the sky (fs_sky)
	// and a new varying broke its interface
	// fs_object clips on the real position; only the drawn one is mirrored back
#ifdef USE_DRAW_CAMERA
	gl_Position = mul(u_drawViewProj, v_position);
	if (gl_Position.w > 0.0f)
	{
		vec2 pixel = vec2((gl_Position.x / gl_Position.w + 1.0f) * 0.5f * u_viewRect.z,
		                  (1.0f - gl_Position.y / gl_Position.w) * 0.5f * u_viewRect.w) +
		             u_drawScreenOffset.xy;
		pixel.x = pixel.x < 0.0f ? 0.0f : (pixel.x < u_viewRect.z ? pixel.x : u_viewRect.z - 1.0f);
		pixel.y = pixel.y < 0.0f ? 0.0f : (pixel.y < u_viewRect.w ? pixel.y : u_viewRect.w - 1.0f);
		gl_Position.xy = vec2(pixel.x / u_viewRect.z * 2.0f - 1.0f, 1.0f - pixel.y / u_viewRect.w * 2.0f) * gl_Position.w;
	}
#else
	gl_Position = mul(u_viewProj, SeaUnmirror(v_position));
#endif // USE_DRAW_CAMERA
#ifdef USE_INSTANCING
	// Window submeshes exist only while the house's windows are lit (by day they fail the LOD test)
	if (u_window.x > 0.0f && !windowLit)
	{
		gl_Position = vec4(2.0f, 2.0f, 2.0f, 1.0f);
	}
#endif // USE_INSTANCING
	v_texcoord0.zw = specular.rg;
	v_position.w = specular.b;
#if defined(USE_ENVIRONMENT) && defined(USE_INSTANCING)
	// The environment map's coordinates: where the normal points across and up the camera's view, from 0 to 0.498. The
	// normal is turned by the model's axes, each made one unit long, so the model's size has no effect.
	vec3 axisX = normalize(instMul(model, vec4(mul(BONE, vec4(1.0f, 0.0f, 0.0f, 0.0f)).xyz, 0.0f)).xyz);
	vec3 axisY = normalize(instMul(model, vec4(mul(BONE, vec4(0.0f, 1.0f, 0.0f, 0.0f)).xyz, 0.0f)).xyz);
	vec3 axisZ = normalize(instMul(model, vec4(mul(BONE, vec4(0.0f, 0.0f, 1.0f, 0.0f)).xyz, 0.0f)).xyz);
	vec3 turnedNormal = axisX * VERTEX_NORMAL.x + axisY * VERTEX_NORMAL.y + axisZ * VERTEX_NORMAL.z;
	vec3 viewNormal = mul(u_view, vec4(turnedNormal, 0.0f)).xyz;
	v_environment = (viewNormal.xy + 1.0f) * 0.498046875f;
#endif // USE_ENVIRONMENT && USE_INSTANCING
}
