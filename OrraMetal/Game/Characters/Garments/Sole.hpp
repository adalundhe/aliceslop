#pragma once
namespace orra::boot {
// ORR2 sole support hull selected in the boot contact study. X and Z
// retain the rocker's authored precision. Y is asymmetric in the mesh.
struct Station {
	double x, z;
	float left, right;
};
inline constexpr Station tread[] = { { -7.5, .10, -8.8f, 8.8f },
									 { -.3, .10, -8.8f, 8.8f },
									 { 14.2257, .1914, -13.34285f, 4.22018f },
									 { 15.5185, .2315, -12.94486f, 4.56160f },
									 { 16.6797, .3107, -12.45091f, 4.95564f },
									 { 17.6926, .4309, -11.86505f, 5.39318f },
									 { 18.5422, .5845, -11.19970f, 5.87016f },
									 { 19.2162, .7519, -10.47643f, 6.38854f },
									 { 19.7048, .9044, -9.72379f, 6.95459f },
									 { 20.0008, 1.0116, -8.97260f, 7.57466f },
									 { 20.1, 1.0503, -8.25f, 8.25f } };
} // namespace orra::boot
