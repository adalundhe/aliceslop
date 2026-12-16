#pragma once
#include "Shared.h"
#include "Furrow.h"
#include "HandSkin.h"
#include "SettingStudy.hpp"
#include "Dress.hpp"
#include "EyeStudy.hpp"

namespace orra {
class Registry;
struct Entity;

// A contiguous final range in the one submitted mesh. Skin and nail
// corners precede leather. UV splits share their NH01 source.
struct GloveMesh {
	unsigned first = 0, sites[2]{};
	std::vector<HandBind> bind;
	std::vector<HandDelta> fields;
	std::vector<HandPaint> paint;
	std::vector<KnuckleSite> skin;
};
struct Nell {
	Mesh mesh;
	GloveMesh hands;
	furrow::Field labial;
	std::shared_ptr<const DressStudy> dress;
	std::shared_ptr<const SettingStudy> settings;
	std::vector<Delta> samples;
	std::vector<NeckSite> neck;
	std::vector<uint32_t> faceMap;
	std::vector<FaceDelta> fields;
	std::vector<Lash> lashes;
	// Single staging pass on the original mesh. Tag both margins and lashes
	// for shading without splitting geometry or changing a motion row.
	std::vector<LidFrame> prepareEyes( EyeStudy* study = nullptr );
	static NeckPose Cervical( float key, float influence );
	uint32_t stride = 0;
	void load( const Registry& world, Entity owner, const std::string& dir = "AliceSlop/Content/Orra/" );
	void load( const std::string& dir = "AliceSlop/Content/Orra/" );
};
} // namespace orra
