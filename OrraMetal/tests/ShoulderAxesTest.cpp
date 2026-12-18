#include "Game/Runtime/ProjectConfig.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include <cstdio>
#include <cmath>
using namespace engine::rigging::frontier;
using engine::animation::quatRotate;
using engine::core::V3;
int main(){
	auto settingsPtr = game::orra::runtime::projectRegistry();
	auto& registry = *settingsPtr;
	const auto settings=*engine::core::requireConfigOrThrow(AnatomicalSkeletonRigConfig::loadDefaultConfig(registry));
	const AnatomicalSkeletonRig rig(settings);
	unsigned towardsCentre=0,negativeElev=0,anchorOff=0;
	float elev[2]={},out[2]={},peak=0,asymmetry=0;
	V3 reference[181][3]{};
	for(int k=0;k<2;k++){
		const auto& side=orra::skeleton::side(k);
		// The engine uses left +Y and the character uses right +Y.
		const V3 mirror{1,-1,1};
		const V3 clav=mirror*(side.shoulder-side.clavicle);
		const float lateral=k?-1.f:1.f;
		const V3 down{0,0,-1};
		for(int pulse=0;pulse<=180;pulse++){
			ShoulderRigInput input{};
			input.isRightSide=k==1;
			input.armElevationDeg=float(pulse);
			auto r=rig.solveScapulothoracicShoulder(input);
			for (int axis=0; axis<3; ++axis) {
				V3 ray{};
				ray[axis]=1.f;
				const auto aimed=quatRotate(r.clavicleLocalRot,k?ray*mirror:ray);
				if(!k) reference[pulse][axis]=aimed;
				else asymmetry=std::max(asymmetry,simd_distance(aimed,mirror*reference[pulse][axis]));
			}
			const V3 socket=quatRotate(r.clavicleLocalRot,clav);
			const V3 distal=quatRotate(r.humerusLocalRot,down);
			const float rise=socket.z-clav.z;
			const float outside=lateral*distal.y;
			peak=std::max(peak,std::abs(r.ellipsoidSignedErrorCm));
			if(rise<-.0001f) negativeElev++;
			if(outside<-.0001f) towardsCentre++;
			if(lateral*r.scapulaAnchorChestCm.y<=0) anchorOff++;
			if(pulse==90){elev[k]=rise;out[k]=outside;}
		}
	}
	std::printf("both sides 362 solves. negative socket elevations %u medially rotating %u wrong scapula %u residual %.7g cm, at 90 rise %.6g %.6g cm lateral %.6g %.6g\n",negativeElev,towardsCentre,anchorOff,peak,elev[0],elev[1],out[0],out[1]);
	std::printf("Maximum clavicle reflection error %.7g\n",asymmetry);
	return (asymmetry>1.e-5f||negativeElev||towardsCentre||anchorOff||peak>.01f)?2:0;
}
