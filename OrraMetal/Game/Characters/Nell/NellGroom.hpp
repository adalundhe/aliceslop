#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/NellContact.h"
#include <cmath>

namespace orra {
// Measurements after the Blender gravity settle in ND01. The solver consumes
// a profile rather than discovering landmarks or picking an animation.
struct NellGroom {
	struct Back {
		// Neutral relative frame of the thorax within the skull. The settled
		// guide already contains the corresponding stationary body clearance.
		static constexpr V4 calm[6] = { { 0, 0, 0, 1 }, {}, {}, {}, { 0, 0, 0, 1 }, { 0, 0, 0, 129 } };

		// Sector medians from the 32 long ND01 guides after gravity settle.
		// The pair at 149 cm follows the tie. Each lower row has 14 cm drop.
		static constexpr V4 bind[] = { { -10.88f, -7.22f, 149, 1 }, { -11.47f, 4.75f, 149, 1 },
									   { -13.85f, -4.25f, 135, 1 }, { -12.35f, 8.88f, 135, 1 },
									   { -13.82f, -5.98f, 121, 1 }, { -12.88f, 12.03f, 121, 1 },
									   { -15.70f, -.12f, 107, 1 },	{ -13.44f, 14.75f, 107, 1 } };
		struct Shell {
			V3 center, radii;
		};
		// Art/nell_drape.py volumes 6–8 in reflected bind centimetres. The
		// upper two follow the ribs here as a reduced shoulder approximation.
		static constexpr Shell contact[] = { { { -2.525f, .833f, 137.184f }, { 8.7f, 15.3f, 5.8f } },
											 { { -2.225f, .733f, 129.384f }, { 10.4f, 13.7f, 12.2f } },
											 { { -.195f, 2.518f, 124.318f }, { 11.2f, 12.9f, 15.2f } } };
	};
	struct Side {
		static ContactShape surface() { return nellContactShape(); }
		static constexpr unsigned required = ( 1u << 18 ) - 1u;
		// Head forms including the independent concha, hinge and right
		// mourning comb. Positive and negative signs select a single side.
		struct Shell {
			V3 center, radii;
			int side;
		};
		static constexpr Shell head[] = { { { -.5f, 0, 154.1f }, { 8.8f, 7.5f, 9.45f }, 0 },
										  { { 3.9f, 0, 150.6f }, { 5.1f, 6.1f, 6.4f }, 0 },
										  { { -1.7f, 7.4f, 151.2f }, { 2.94f, 1.52f, 3.75f }, 0 },
										  { { .6f, 7.1f, 149.1f }, { .89f, .64f, 1.44f }, 0 },
										  { { 2.9f, 9.6f, 156.5f }, { 1.65f, .9f, 2.14f }, 1 } };
		static constexpr V3 gem{ .92f, .8f, 1.18f };
		static constexpr float shoulder = 146.f;
		static constexpr Shell trunk[] = { { { -2.525f, .833f, 137.184f }, { 8.9f, 15.5f, 6.f }, 0 },
										   { { -2.225f, .733f, 129.384f }, { 10.6f, 13.9f, 12.4f }, 0 } };
		// Artistic response parameters at SimulationHz. The coefficients
		// are rig choices, not measured human material constants.
		static constexpr float archSpring = 890.f, rootSpring = 142.f, tipSpring = 58.f;
		static constexpr float archBend = .036f, looseBend = .0075f;
		static constexpr float archDamping = 38.f, looseDamping = 12.f, waterDamping = 7.4f;
		static constexpr float guideDrag = .0014f, seatDepth = .51f, releaseDepth = .73f;
		static constexpr float shear = .81f, wetShear = .22f, crownSpring = 310.f, loadedSpring = 660.f;
		static constexpr float crownDamping = 23.f, wetDamping = 9.f;
		static constexpr float along = .71f, across = .42f, bias = .18f;
		static constexpr float nail = .31f, knuckle = .09f, reach = 18.f, gripLimit = 22.f;
		static constexpr V3 handCentre{ 0, 7.f, 154.f };
		// Fitted-path selection belongs to Nell's authored grooming data.
		// A second groom can supply a different root and terminal chart.
		static bool overBrow( V3 p ) {
			// NL01 carries another family of roots forward of the ND01
			// temple guides. Both sets can reach the same terminal cell.
			return p.z > 159.95f && p.x > 6.f &&
				   ( ( p.y < 0.f && p.y > -4.31f ) || ( p.y > 0.f && p.y < 3.58f ) );
		}
		template <class Knot> static unsigned loose( const Knot* k, unsigned count ) {
			const auto root = k[0].p.xyz, tip = k[count - 1].p.xyz;
			// The short loose lengths over each ear end before the long
			// trailing locks. Keep the whole chain together, including the
			// exposed first filament beside the earring.
			if ( root.x < -.8f && root.x > -2.15f && root.z > 154.f && root.z < 156.f &&
				 std::abs( root.y ) > 7.6f && tip.z < 146.f && tip.z > 136.f && tip.x < 1.f ) {
				bool side = true;
				for ( unsigned i = 0; i < count; ++i )
					side &= k[i].p.x < 1.f && k[i].p.y * root.y > 0.f;
				if ( side )
					return 9;
			}
			if ( root.x < 3.f || root.z < 155.f || std::abs( root.y ) < 1.2f )
				return 0;
			// Both ends of the two comb arches are pinned. Do not enlist
			// over-crown paths which cross the part or stop above the ear.
			if ( tip.x < -9.5f && tip.z < 155.f && tip.z > 151.f && root.y * tip.y > 0.f )
				return 7;
			if ( tip.z >= 150.f || tip.x < 2.f || std::abs( tip.y ) < 4.f || root.y * tip.y <= 0.f )
				return 0;
			const auto shoulder = k[count / 4].p.xyz;
			if ( std::abs( shoulder.y ) < 4.3f )
				return 0;
			if ( root.x < 4.72f && std::abs( root.y ) > 5.63f && root.z < 159.64f ) {
				bool side = true;
				for ( unsigned i = 0; i < count; ++i )
					side &= k[i].p.x >= 1.f && k[i].p.y * root.y > 0.f;
				if ( side )
					return 9;
			}
			const unsigned side = root.y < 0.f ? 1 : 4;
			// A knot-count fraction changes with subdivision. Use a material
			// site below the shared turn to distinguish the crossing guides.
			for ( unsigned j = 1; j < count; ++j )
				if ( k[j].p.z < 156.5f ) {
					if ( overBrow( root ) ) {
						const float y = std::abs( k[j].p.y );
						return side + ( y > 6.45f ? 0u : y > 5.84f ? 1u : 2u );
					}
					return side + ( k[j].p.x < 5.44f ? 0u : k[j].p.x < 6.45f ? 1u : 2u );
				}
			return 0;
		}

		static constexpr float radius[]{ .66f, .68f, .63f, .56f, .81f };
		// Resampled at 2.1 cm from the follicles on ND01 paths 47..45,
		// 37..35, then the two attachment spans on paths 325 and 317.
		// Path 887 supplies the short curl and its separate follicle tangent. Path 424 supplies its opposite.
		// Paths 541 and 457 follow the free curls at the sides. Extrapolate the last direction only on extra
		// length. Six NL01 guides with a second hairline supply the measured
		// forward fan, in left then right order. These describe this groom alone.
		static constexpr float spacing = NellGuideSpacing;
		static constexpr V3 exitTangent[18]{ { -.473f, -.85624f, -.20767f },
											 { -.51407f, -.80941f, -.28388f },
											 { -.52102f, -.76592f, -.37670f },
											 { -.46682f, .86929f, -.16252f },
											 { -.45901f, .86719f, -.19309f },
											 { -.44597f, .85394f, -.26813f },
											 {},
											 {},
											 { .39655f, -.27638f, -.87542f },
											 { 0.340146f, 0.090811f, -0.935977f },
											 { -0.186078f, -0.092895f, -0.978134f },
											 { -0.212777f, 0.459651f, -0.862234f },
											 { -0.057116f, -0.820518f, -0.568760f },
											 { 0.554808f, -0.587023f, -0.589569f },
											 { 0.753073f, -0.281425f, -0.594711f },
											 { -0.300398f, 0.926935f, -0.224841f },
											 { -0.106501f, 0.943537f, -0.313681f },
											 { 0.077370f, 0.918101f, -0.388721f } };
		static constexpr V3 bind[18][13] = {
			{ { 5.5232f, -4.6114f, 160.8719f },
			  { 4.9385f, -6.0269f, 159.7209f },
			  { 5.0036f, -6.6133f, 157.7074f },
			  { 4.8763f, -6.8566f, 155.6413f },
			  { 4.8877f, -6.7417f, 153.5555f },
			  { 4.9294f, -6.8536f, 151.4590f },
			  { 5.0387f, -6.9224f, 149.3634f },
			  { 5.3090f, -6.8825f, 147.2819f },
			  { 5.7490f, -6.8369f, 145.2295f },
			  { 6.2609f, -6.9095f, 143.1948f },
			  { 6.7070f, -7.1332f, 141.1556f },
			  { 6.6484f, -7.2098f, 139.0708f },
			  { 6.3636f, -7.1885f, 136.9903f } },
			{ { 5.8704f, -4.5615f, 160.4541f },
			  { 5.3458f, -6.0155f, 159.3092f },
			  { 5.8180f, -6.6472f, 157.3668f },
			  { 5.9408f, -6.8069f, 155.3042f },
			  { 5.9129f, -6.7821f, 153.2166f },
			  { 5.9294f, -6.9372f, 151.1224f },
			  { 6.0510f, -7.0295f, 149.0290f },
			  { 6.3742f, -7.0167f, 146.9555f },
			  { 6.8526f, -7.0655f, 144.9120f },
			  { 7.3259f, -7.2712f, 142.8773f },
			  { 7.3497f, -7.3458f, 140.7931f },
			  { 7.1175f, -7.2860f, 138.7068f },
			  { 6.8854f, -7.2262f, 136.6205f } },
			{ { 6.2182f, -4.4879f, 160.0317f },
			  { 5.7128f, -5.9613f, 158.8701f },
			  { 6.6563f, -6.6497f, 157.1293f },
			  { 7.0014f, -6.7850f, 155.1172f },
			  { 6.9121f, -6.8293f, 153.0328f },
			  { 6.8663f, -7.0616f, 150.9463f },
			  { 6.9586f, -7.2098f, 148.8551f },
			  { 7.2983f, -7.2723f, 146.7851f },
			  { 7.7502f, -7.4705f, 144.7445f },
			  { 7.8773f, -7.6110f, 142.6682f },
			  { 7.6514f, -7.5387f, 140.5816f },
			  { 7.4229f, -7.4664f, 138.4953f },
			  { 7.1944f, -7.3941f, 136.4090f } },
			{ { 6.4330f, 4.0128f, 160.8278f },
			  { 5.5586f, 5.6320f, 160.0027f },
			  { 5.2636f, 6.3977f, 158.0740f },
			  { 4.8845f, 6.8858f, 156.0744f },
			  { 4.8683f, 6.7495f, 153.9990f },
			  { 4.9325f, 7.0124f, 151.9168f },
			  { 5.0597f, 7.2195f, 149.8312f },
			  { 5.2913f, 7.3350f, 147.7480f },
			  { 5.6525f, 7.3929f, 145.6804f },
			  { 6.1237f, 7.4825f, 143.6363f },
			  { 6.6449f, 7.6387f, 141.6084f },
			  { 7.1318f, 7.9328f, 139.5876f },
			  { 7.4319f, 8.2829f, 137.5461f } },
			{ { 6.8367f, 3.9314f, 160.1940f },
			  { 5.9895f, 5.5904f, 159.3777f },
			  { 6.0027f, 6.4963f, 157.4936f },
			  { 5.9007f, 6.8499f, 155.4605f },
			  { 5.9030f, 6.8573f, 153.3832f },
			  { 5.9552f, 7.1263f, 151.3013f },
			  { 6.0735f, 7.3488f, 149.2169f },
			  { 6.3388f, 7.4609f, 147.1372f },
			  { 6.7520f, 7.5562f, 145.0808f },
			  { 7.2486f, 7.7251f, 143.0476f },
			  { 7.7233f, 8.0356f, 141.0263f },
			  { 7.9648f, 8.3800f, 138.9777f },
			  { 7.6641f, 8.5422f, 136.9067f } },
			{ { 7.1419f, 3.8604f, 159.5036f },
			  { 6.3644f, 5.5417f, 158.6267f },
			  { 6.8379f, 6.6242f, 156.9119f },
			  { 6.9483f, 6.7710f, 154.8801f },
			  { 6.9349f, 6.9725f, 152.8069f },
			  { 6.9855f, 7.2792f, 150.7301f },
			  { 7.1417f, 7.5137f, 148.6502f },
			  { 7.4820f, 7.6531f, 146.5836f },
			  { 7.9600f, 7.8432f, 144.5481f },
			  { 8.4501f, 8.1694f, 142.5330f },
			  { 8.6813f, 8.5185f, 140.4844f },
			  { 8.4263f, 8.6684f, 138.4053f },
			  { 8.1646f, 8.8162f, 136.3270f } },
			{ { 5.5862f, -4.7483f, 160.3184f },
			  { 4.6684f, -5.8274f, 158.7688f },
			  { 3.6477f, -6.8815f, 157.2673f },
			  { 2.3268f, -7.8277f, 155.9491f },
			  { 0.6366f, -8.3945f, 154.8515f },
			  { -1.2303f, -8.6092f, 153.9210f },
			  { -3.2760f, -8.5156f, 153.5274f },
			  { -5.3210f, -8.1044f, 153.7016f },
			  { -7.2078f, -7.4440f, 154.3271f },
			  { -8.8934f, -6.5221f, 154.3184f },
			  { -10.4745f, -5.4084f, 153.5002f },
			  { -12.0594f, -4.3024f, 152.6785f },
			  { -13.6458f, -3.1980f, 151.8579f } },
			{ { 6.2947f, 4.2115f, 160.4442f },
			  { 5.3701f, 5.3572f, 158.9470f },
			  { 4.3589f, 6.4306f, 157.4527f },
			  { 3.1392f, 7.3889f, 156.0415f },
			  { 1.5608f, 8.1337f, 154.8876f },
			  { -0.3149f, 8.5599f, 154.0609f },
			  { -2.3444f, 8.6935f, 153.5737f },
			  { -4.4198f, 8.4313f, 153.5904f },
			  { -6.3765f, 7.8388f, 154.0448f },
			  { -8.1676f, 7.0315f, 154.6859f },
			  { -9.7538f, 5.9174f, 153.8779f },
			  { -11.3343f, 4.8072f, 153.0536f },
			  { -12.9207f, 3.7028f, 152.2330f } },
			{ { 4.1134f, -6.2111f, 158.7650f },
			  { 4.9643f, -6.7845f, 156.9328f },
			  { 5.5321f, -7.0184f, 154.9777f },
			  { 5.7161f, -6.7835f, 152.8993f },
			  { 5.9038f, -6.4401f, 150.8364f },
			  { 6.1746f, -6.1102f, 148.7805f },
			  { 6.5100f, -5.9086f, 146.7178f },
			  { 6.8390f, -5.8819f, 144.6449f },
			  { 7.1274f, -5.9603f, 142.5668f },
			  { 7.3523f, -5.8886f, 140.4801f },
			  { 7.5772f, -5.8169f, 138.3934f },
			  { 7.8021f, -5.7453f, 136.3067f },
			  { 8.0270f, -5.6736f, 134.2200f } },
			{ { 3.9718f, 6.2459f, 158.8133f },
			  { 4.7099f, 6.4600f, 156.8592f },
			  { 5.2094f, 6.6090f, 154.8436f },
			  { 5.3360f, 6.6494f, 152.7488f },
			  { 5.5396f, 6.6171f, 150.6601f },
			  { 5.8884f, 6.6360f, 148.5902f },
			  { 6.3044f, 6.7884f, 146.5380f },
			  { 6.6486f, 7.1370f, 144.4970f },
			  { 6.9204f, 7.4955f, 142.4472f },
			  { 7.0882f, 7.6110f, 140.3580f },
			  { 7.2283f, 7.6646f, 138.2634f },
			  { 7.3684f, 7.7182f, 136.1688f },
			  { 7.5085f, 7.7718f, 134.0741f } },
			{ { -1.4832f, -8.2796f, 155.0060f },
			  { -1.7839f, -8.6767f, 152.9707f },
			  { -2.1251f, -8.8932f, 150.9132f },
			  { -2.6159f, -9.1127f, 148.8840f },
			  { -3.2739f, -9.2719f, 146.8975f },
			  { -4.0773f, -9.3085f, 144.9581f },
			  { -5.0159f, -9.5842f, 143.1077f },
			  { -6.2991f, -10.4437f, 141.7306f },
			  { -7.6597f, -11.5807f, 140.6096f },
			  { -8.9902f, -12.7091f, 139.4407f },
			  { -10.3208f, -13.8374f, 138.2717f },
			  { -11.6514f, -14.9658f, 137.1028f },
			  { -12.9820f, -16.0941f, 135.9339f } },
			{ { -1.3753f, 8.1820f, 155.1508f },
			  { -1.6722f, 8.7728f, 153.1731f },
			  { -1.9988f, 9.2266f, 151.1492f },
			  { -2.4047f, 9.6439f, 149.1321f },
			  { -2.9348f, 9.9345f, 147.1222f },
			  { -3.6004f, 10.1139f, 145.1389f },
			  { -4.2919f, 10.5247f, 143.2040f },
			  { -4.9956f, 11.3645f, 141.4176f },
			  { -5.7629f, 12.6777f, 139.9904f },
			  { -6.5330f, 14.0419f, 138.6015f },
			  { -7.3252f, 15.2899f, 137.1099f },
			  { -8.1173f, 16.5379f, 135.6182f },
			  { -8.9095f, 17.7858f, 134.1265f } },
			// The inner NL01 filaments start on a different line of follicles.
			// Unlike the ND01 side locks, their first turn is towards the brow.
			{ { 6.2889f, -4.2029f, 160.5062f },
			  { 6.1283f, -5.8017f, 159.1721f },
			  { 5.7381f, -6.5873f, 157.2765f },
			  { 5.3889f, -6.9593f, 155.2480f },
			  { 5.1864f, -7.1081f, 153.1785f },
			  { 5.4824f, -7.2479f, 151.1053f },
			  { 5.9278f, -7.4192f, 149.0608f },
			  { 6.4174f, -7.6483f, 147.0317f },
			  { 6.8493f, -7.9057f, 144.9930f },
			  { 7.2139f, -8.0115f, 142.9299f },
			  { 7.5518f, -7.8663f, 140.8634f },
			  { 7.7468f, -7.6366f, 138.7889f },
			  { 7.5330f, -7.3753f, 136.7194f } },
			{ { 6.2889f, -4.2029f, 160.5062f },
			  { 7.0566f, -5.3825f, 159.0132f },
			  { 6.6516f, -6.0264f, 157.0667f },
			  { 6.2769f, -6.0924f, 155.0073f },
			  { 6.0913f, -6.3055f, 152.9406f },
			  { 6.3736f, -6.4723f, 150.8666f },
			  { 6.7175f, -6.6415f, 148.8027f },
			  { 7.0520f, -6.9038f, 146.7468f },
			  { 7.2761f, -7.1975f, 144.6801f },
			  { 7.4015f, -7.3733f, 142.5918f },
			  { 7.3488f, -7.4066f, 140.4970f },
			  { 7.0306f, -7.1745f, 138.4363f },
			  { 6.6706f, -6.8875f, 136.3874f } },
			{ { 6.2889f, -4.2030f, 160.5062f },
			  { 7.2871f, -4.9077f, 158.9158f },
			  { 6.8963f, -5.3829f, 156.9327f },
			  { 6.5747f, -5.2578f, 154.8666f },
			  { 6.5354f, -5.6152f, 152.8300f },
			  { 6.8406f, -5.8207f, 150.7628f },
			  { 7.2708f, -6.0206f, 148.7175f },
			  { 7.7369f, -6.2586f, 146.6840f },
			  { 8.1567f, -6.5891f, 144.6534f },
			  { 8.5115f, -6.9100f, 142.6089f },
			  { 8.8055f, -7.1394f, 140.5424f },
			  { 8.9710f, -7.2830f, 138.4562f },
			  { 8.7685f, -7.1845f, 136.3723f } },
			{ { 7.2026f, 3.3565f, 160.2266f },
			  { 6.5112f, 5.2419f, 159.6269f },
			  { 5.9559f, 6.4878f, 158.1577f },
			  { 5.6293f, 6.6117f, 156.1099f },
			  { 5.3099f, 6.4847f, 154.0572f },
			  { 5.3969f, 7.0244f, 152.0453f },
			  { 5.7069f, 7.5344f, 150.0319f },
			  { 6.0920f, 8.1050f, 148.0486f },
			  { 6.4041f, 8.8444f, 146.1093f },
			  { 6.6289f, 9.7119f, 144.2105f },
			  { 6.7600f, 10.6157f, 142.3200f },
			  { 6.6427f, 11.3078f, 140.3524f },
			  { 6.2907f, 11.4455f, 138.2905f } },
			{ { 7.2026f, 3.3564f, 160.2266f },
			  { 6.9641f, 5.2379f, 159.3532f },
			  { 6.5993f, 6.0233f, 157.4799f },
			  { 6.2262f, 6.1044f, 155.4258f },
			  { 5.9449f, 6.2854f, 153.3688f },
			  { 6.2292f, 6.7923f, 151.3517f },
			  { 6.5723f, 7.3296f, 149.3513f },
			  { 6.9682f, 8.0197f, 147.4090f },
			  { 7.2699f, 8.9267f, 145.5408f },
			  { 7.4856f, 10.0166f, 143.7601f },
			  { 7.5681f, 11.1750f, 142.0134f },
			  { 7.2841f, 11.8190f, 140.0593f },
			  { 6.9130f, 11.9641f, 137.9982f } },
			{ { 7.2027f, 3.3565f, 160.2266f },
			  { 7.3011f, 5.0956f, 159.1159f },
			  { 6.9723f, 5.6765f, 157.1508f },
			  { 6.6029f, 5.4935f, 155.0957f },
			  { 6.4231f, 5.7755f, 153.0533f },
			  { 6.7995f, 6.2226f, 151.0368f },
			  { 7.2422f, 6.6653f, 149.0331f },
			  { 7.7429f, 7.2037f, 147.0667f },
			  { 8.2040f, 7.9666f, 145.1666f },
			  { 8.6267f, 8.9455f, 143.3595f },
			  { 9.0216f, 10.1399f, 141.6798f },
			  { 9.2818f, 11.4021f, 140.0257f },
			  { 9.0648f, 12.0565f, 138.0649f } },
		};

		// Outer NG03 fitted positions after ND01. A few interstices between
		// the rooted hair and the hanging lock are interpolated for bending.
		// The support carries no pigment or area of its own.
		static constexpr float left[10][12]{
			{ 4.84f, 5.f, 5.9f, 6.6f, 7.4f, 8.4f, 9.72f, 9.73f, 9.72f, 10.50f, 10.20f, 9.76f },
			{ 5.26f, 5.4f, 6.1f, 6.9f, 7.7f, 8.6f, 9.62f, 9.60f, 10.29f, 10.43f, 9.92f, 9.71f },
			{ 5.50f, 5.45f, 6.2f, 7.2f, 8.2f, 8.86f, 9.31f, 9.34f, 10.20f, 10.05f, 10.27f, 9.87f },
			{ 5.46f, 5.46f, 6.2f, 7.f, 8.f, 8.68f, 9.f, 8.88f, 9.85f, 9.82f, 10.26f, 9.72f },
			{ 5.43f, 5.45f, 6.7f, 7.5f, 8.f, 8.57f, 8.75f, 8.95f, 9.4f, 9.69f, 9.61f, 9.03f },
			{ 5.34f, 5.43f, 7.88f, 8.13f, 8.63f, 9.02f, 9.14f, 9.19f, 9.64f, 9.72f, 9.30f, 7.94f },
			{ 5.15f, 5.23f, 7.88f, 8.3f, 8.68f, 9.13f, 9.14f, 9.01f, 9.38f, 9.f, 8.61f, 7.78f },
			{ 4.58f, 5.49f, 7.46f, 8.06f, 8.30f, 8.65f, 8.83f, 8.89f, 8.89f, 8.73f, 8.44f, 7.61f },
			{ 4.67f, 5.74f, 6.99f, 7.50f, 8.27f, 8.43f, 8.47f, 8.54f, 8.59f, 8.50f, 7.83f, 6.7f },
			{ 4.77f, 5.79f, 6.25f, 6.97f, 7.53f, 7.58f, 7.65f, 7.8f, 7.46f, 6.47f, 5.06f, 4.7f } };
		static constexpr float right[10][12]{
			{ 5.00f, 5.25f, 5.86f, 6.85f, 7.72f, 8.64f, 9.93f, 10.20f, 10.69f, 10.92f, 10.26f, 10.48f },
			{ 5.15f, 5.25f, 5.96f, 6.90f, 7.82f, 8.74f, 9.77f, 9.90f, 10.52f, 10.78f, 10.65f, 9.95f },
			{ 5.05f, 5.40f, 6.07f, 7.05f, 7.96f, 8.79f, 9.48f, 9.46f, 10.43f, 10.48f, 10.37f, 9.31f },
			{ 5.05f, 5.76f, 6.41f, 7.72f, 8.70f, 8.70f, 9.12f, 8.75f, 10.10f, 9.48f, 9.98f, 8.59f },
			{ 5.04f, 5.99f, 6.62f, 8.25f, 8.46f, 8.91f, 8.97f, 9.09f, 9.57f, 9.52f, 9.29f, 8.27f },
			{ 5.10f, 6.31f, 8.20f, 8.71f, 8.77f, 9.14f, 9.27f, 9.08f, 9.56f, 9.80f, 9.00f, 7.43f },
			{ 5.13f, 6.41f, 8.21f, 8.85f, 9.05f, 9.29f, 9.37f, 9.14f, 9.39f, 9.46f, 8.28f, 7.41f },
			{ 5.00f, 5.56f, 7.56f, 8.69f, 9.01f, 9.31f, 9.35f, 9.32f, 9.09f, 8.59f, 8.14f, 7.49f },
			{ 5.01f, 5.26f, 7.46f, 8.30f, 9.06f, 9.28f, 9.18f, 8.93f, 8.59f, 8.51f, 8.15f, 6.21f },
			{ 5.14f, 5.72f, 6.85f, 7.16f, 8.20f, 8.14f, 8.68f, 8.50f, 7.90f, 6.48f, 5.17f, 4.62f } };
	};
};
} // namespace orra
