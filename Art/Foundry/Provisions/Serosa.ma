//Maya ASCII 2027ff03 scene
//Name: Serosa.ma
//Last modified: Wed, Dec 16, 2026 10:55:33 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "15DCE8AC-1749-79F4-B4EA-2CA7F8AA9F23";
createNode transform -s -n "persp";
	rename -uid "3A116863-D143-4466-2A6F-27B7DE680B6E";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "8FC83BBA-A64E-CFF3-DFF7-79B09B49AB30";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "DF76F85F-EE4A-48DC-6DA7-52B72D48E809";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "41B7C837-D749-0298-FCE1-6B90970817A4";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "top";
	setAttr ".den" -type "string" "top_depth";
	setAttr ".man" -type "string" "top_mask";
	setAttr ".hc" -type "string" "viewSet -t %camera";
	setAttr ".o" yes;
createNode transform -s -n "front";
	rename -uid "CA7B13F2-2646-6BB2-C0E3-919AA4B49DE2";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "D611D22C-FC4F-7741-A6B6-F6A55EF3EF7E";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "front";
	setAttr ".den" -type "string" "front_depth";
	setAttr ".man" -type "string" "front_mask";
	setAttr ".hc" -type "string" "viewSet -f %camera";
	setAttr ".o" yes;
createNode transform -s -n "side";
	rename -uid "2772FFD0-D94D-9253-1D1C-6F8548A88964";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "095442F2-A041-A333-2AD4-AC9CF2E0EA6A";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "MaterialGutVeilCoupon";
	rename -uid "9981CEE0-1B4D-699F-21B9-438AA2665920";
	setAttr ".t" -type "double3" 0 -0.198 0 ;
createNode mesh -n "MaterialGutVeilCouponShape" -p "MaterialGutVeilCoupon";
	rename -uid "EA70B590-AA43-DB61-AE37-35A30909A1D4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialGutBeadsCoupon";
	rename -uid "6EBAE200-F546-C48C-4245-2A8FA3CA05F7";
	setAttr ".t" -type "double3" 95 -0.198 0 ;
createNode mesh -n "MaterialGutBeadsCouponShape" -p "MaterialGutBeadsCoupon";
	rename -uid "69C11255-A747-347F-94EB-C58FD1564B24";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialVentricularVeilCoupon";
	rename -uid "D2AA025D-2A46-48BD-4846-39B1F178492D";
	setAttr ".t" -type "double3" 190 -0.198 0 ;
createNode mesh -n "MaterialVentricularVeilCouponShape" -p "MaterialVentricularVeilCoupon";
	rename -uid "B4868979-154C-68A7-5147-44A4BCBB8D1B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialCoronaryBedCoupon";
	rename -uid "A14D03FD-FC40-F658-0638-01AF32C9BE1E";
	setAttr ".t" -type "double3" 285 -0.198 0 ;
createNode mesh -n "MaterialCoronaryBedCouponShape" -p "MaterialCoronaryBedCoupon";
	rename -uid "A9A6FD6B-D34C-89BA-5569-7C83046270DD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialPleuralLustreCoupon";
	rename -uid "76BD3DF2-BE40-73BC-D9E7-398F58B93B57";
	setAttr ".t" -type "double3" 380 -0.209 0 ;
createNode mesh -n "MaterialPleuralLustreCouponShape" -p "MaterialPleuralLustreCoupon";
	rename -uid "30EF9874-C246-CE40-D24C-BFBD01FE51CE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialCostalFaceCoupon";
	rename -uid "68EC33C6-F64A-C3B6-6FB5-9A9E4DDBC5A1";
	setAttr ".t" -type "double3" 475 -0.231 0 ;
createNode mesh -n "MaterialCostalFaceCouponShape" -p "MaterialCostalFaceCoupon";
	rename -uid "B02F30DA-984D-33A4-DAA5-5A8C5586D02F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialAlveolarCutCoupon";
	rename -uid "25A4EC7F-CF4F-8336-5494-4BA490182DD4";
	setAttr ".t" -type "double3" 0 -0.0814 58 ;
createNode mesh -n "MaterialAlveolarCutCouponShape" -p "MaterialAlveolarCutCoupon";
	rename -uid "09A16544-8748-B3E1-AFDC-E1AC1BA866D3";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialPortalVeilCoupon";
	rename -uid "289EAEA2-964B-2337-0F4B-5AB2F1B90FB6";
	setAttr ".t" -type "double3" 95 -0.2838 58 ;
createNode mesh -n "MaterialPortalVeilCouponShape" -p "MaterialPortalVeilCoupon";
	rename -uid "4546314F-AE47-3EEE-D218-96904FEB991B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialRenalCapsuleCoupon";
	rename -uid "CDFBF181-AE4E-C3E7-3346-6DB55060FAFC";
	setAttr ".t" -type "double3" 190 -0.17600000000000002 58 ;
createNode mesh -n "MaterialRenalCapsuleCouponShape" -p "MaterialRenalCapsuleCoupon";
	rename -uid "85CD2C51-AE49-A2DA-072F-EAAECB53936F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialCorticalPiaCoupon";
	rename -uid "69F90807-FA43-7AEF-9799-628C468F4C24";
	setAttr ".t" -type "double3" 285 -0.264 58 ;
createNode mesh -n "MaterialCorticalPiaCouponShape" -p "MaterialCorticalPiaCoupon";
	rename -uid "90CEFDF0-C643-E73C-FC20-C0BE792F85F4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialCranialDuraCoupon";
	rename -uid "08623A83-AC45-20C2-DB14-198563EAA6F1";
	setAttr ".t" -type "double3" 380 -0.275 58 ;
createNode mesh -n "MaterialCranialDuraCouponShape" -p "MaterialCranialDuraCoupon";
	rename -uid "ABAA175C-9843-2721-81C4-09A4AD85DCE4";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialSplenicCoverCoupon";
	rename -uid "F8850CB1-6641-7DBD-6693-5DA9BB05D9E9";
	setAttr ".t" -type "double3" 475 -0.20097 58 ;
createNode mesh -n "MaterialSplenicCoverCouponShape" -p "MaterialSplenicCoverCoupon";
	rename -uid "B1383417-8844-ED45-6D64-D6B876B549C8";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode lightLinker -s -n "lightLinker1";
	rename -uid "358691EF-2741-F0A8-4F5C-86BDCED3353E";
	setAttr -s 14 ".lnk";
	setAttr -s 14 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "4212BE1C-AC4E-C4FA-D235-75823748BE9F";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "AED397C2-5C49-0A2B-ABDE-BF971F1BF430";
createNode displayLayerManager -n "layerManager";
	rename -uid "88AD835E-A347-2460-393D-3FA7A4946240";
createNode displayLayer -n "defaultLayer";
	rename -uid "B9C5F5BB-B940-F2E2-AE43-EBA35A2746C2";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "EB8203CC-DC48-2363-C065-5C8ACD47ED53";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "F727A554-084F-38BE-7BB0-84ACE306BC1B";
	setAttr ".g" yes;
createNode ramp -n "MaterialGutVeilBreadth";
	rename -uid "0EE81FD9-124D-194C-C9E5-54B67B7959D7";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGutVeilBreadthFrame";
	rename -uid "B4C4B1FF-2D4C-1F5C-D97B-D3A9931BDCE6";
createNode ramp -n "MaterialGutVeilLength";
	rename -uid "8F7B8F4F-F947-E242-B07B-B99F592640C7";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGutVeilLengthFrame";
	rename -uid "E163A9EE-C040-714C-5A4D-71A403C71781";
createNode noise -n "MaterialGutVeilLobularShape";
	rename -uid "42EF36CA-5544-23E6-6353-79B65246DF40";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGutVeilLobularShapeMatrix";
	rename -uid "5CCCEDDC-374E-AAF5-9EBB-AAAE2CF18470";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.18109131 0.16867065 ;
	setAttr ".r" 19;
createNode noise -n "MaterialGutVeilFlank";
	rename -uid "6345CA42-7948-D699-6824-CCAD86FA1528";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGutVeilFlankMatrix";
	rename -uid "2AB60906-3C42-B56F-718D-49A4A16A6E00";
	setAttr ".re" -type "float2" 13 8 ;
	setAttr ".of" -type "float2" 0.35177612 0.36756897 ;
	setAttr ".r" -19;
createNode noise -n "MaterialGutVeilIslets";
	rename -uid "68486902-814B-570F-B138-D29C5499BBB9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGutVeilIsletsMatrix";
	rename -uid "A1060E49-4C49-DF21-AE54-2993A5BB041A";
	setAttr ".re" -type "float2" 125 78 ;
	setAttr ".of" -type "float2" 0.4392395 0.86100769 ;
createNode noise -n "MaterialGutVeilSurface";
	rename -uid "B55DDE70-6446-428F-508C-2F9F4261E7F2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGutVeilSurfaceMatrix";
	rename -uid "92167979-9B41-05D5-23AC-6E8C1A897D97";
	setAttr ".re" -type "float2" 13 2 ;
	setAttr ".of" -type "float2" 0.82958984 0.8503418 ;
	setAttr ".r" 19;
createNode clamp -n "MaterialGutVeilSpineCurveLimit";
	rename -uid "8721A83F-0049-AE15-0DC1-B39D1E51821E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilSpineCurve";
	rename -uid "60143A0D-DE44-C212-B2A3-14AF4064FB3F";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.17500751 0.17500751 0.17500751 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.28669623 0.28669623 0.28669623 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.45647052 0.45647052 0.45647052 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.5562017 0.5562017 0.5562017 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.59747964 0.59747964 0.59747964 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.65317166 0.65317166 0.65317166 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.63849688 0.63849688 0.63849688 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.4503305 0.4503305 0.4503305 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.21725908 0.21725908 0.21725908 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.1401162 0.1401162 0.1401162 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.23718874 0.23718874 0.23718874 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.39254719 0.39254719 0.39254719 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.52039641 0.52039641 0.52039641 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.61240947 0.61240947 0.61240947 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.69606769 0.69606769 0.69606769 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.79205418 0.79205418 0.79205418 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.89312714 0.89312714 0.89312714 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.95546883 0.95546883 0.95546883 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.90894926 0.90894926 0.90894926 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.71049756 0.71049756 0.71049756 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.42470872 0.42470872 0.42470872 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.21432582 0.21432582 0.21432582 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.1667226 0.1667226 0.1667226 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.19655792 0.19655792 0.19655792 ;
createNode plusMinusAverage -n "MaterialGutVeilMeander";
	rename -uid "13DC8C4D-C44C-B1F8-177B-4BBAE81C49D4";
	setAttr -s 3 ".i1[2]"  -0.079000004;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilMeander0";
	rename -uid "0F5CAFEA-ED43-6DBB-94EA-37A802B1F777";
	setAttr ".i2" 0.10428000000000001;
createNode multDL -n "MaterialGutVeilMeander1";
	rename -uid "2B9B08D2-C644-742B-1A23-7A8D64B04023";
	setAttr ".i2" 0.053720000000000004;
createNode plusMinusAverage -n "MaterialGutVeilMidline";
	rename -uid "06E4DE6D-074C-9492-1A76-09B7323478BF";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilMidline0";
	rename -uid "A311404C-FA49-7325-1B38-28ABBC4F1B4D";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialGutVeilMidline1";
	rename -uid "F1CED389-684F-F941-1B7A-F2B3B6D1A7E3";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilFromMain";
	rename -uid "6ED51500-294E-690E-63A0-44B16982D586";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilFromMain0";
	rename -uid "B08970DB-1C43-BD67-65EB-818D69D1AAAC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilFromMain1";
	rename -uid "435170DA-9F4A-39A9-C195-D9A362F63858";
	setAttr ".i2" -1;
createNode clamp -n "MaterialGutVeilCentralLimit";
	rename -uid "B3BE4534-1740-557B-AC63-94A5250B68BA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilCentral";
	rename -uid "D05DB430-2C4D-8D15-7A97-909B7EF9872B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48199999332427979;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51800000667572021;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot0At";
	rename -uid "7371DA11-1C4D-8AD0-4A05-0F9AB15B57B4";
	setAttr -s 2 ".i1[1]"  -0.092528507;
createNode multDL -n "MaterialGutVeilOffshoot0At0";
	rename -uid "6E6A0B27-7348-704D-83AA-61973B45655C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot0Fan";
	rename -uid "07B88073-3644-948A-C727-3C926F6B72D3";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot0Delta";
	rename -uid "E57A5E3D-2C49-01F5-2DB6-AD864A78CED9";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot0Delta0";
	rename -uid "C955B1AE-2E48-42E5-A452-A09D6C09D897";
	setAttr ".i2" -1.0396912350082452;
createNode multDL -n "MaterialGutVeilOffshoot0Delta1";
	rename -uid "09661187-5E4D-48FE-5157-849511FFDB87";
	setAttr ".i2" 0.6342116533550296;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot0Tangent";
	rename -uid "0A41A7BC-F849-AA4E-4CE1-108A49A288BA";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutVeilOffshoot0Tangent0";
	rename -uid "0D882753-AF4D-E987-C83F-52872DDF6F13";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot0Across";
	rename -uid "A7476044-8E48-5173-C808-22A38ACE993D";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot0Across0";
	rename -uid "57B3695A-9243-CC66-AC8C-8E9ABFDF6ABC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot0Across1";
	rename -uid "288501C4-6E48-C8CC-A842-A8A1F77D645E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutVeilOffshoot0Across2";
	rename -uid "DA6BA06E-F54B-8A0C-48CD-6982326EF99B";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutVeilOffshoot0TipLimit";
	rename -uid "1BF0DBC6-0D44-6ACD-C9EB-E3A1CFC480B2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot0Tip";
	rename -uid "6D246AF8-1340-14CB-3732-C4AE15521740";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48938736319541931;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51061266660690308;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutVeilOffshoot0EndLimit";
	rename -uid "3DF74972-4347-3159-A33B-5E98901207FE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot0End";
	rename -uid "B9B5387B-B746-043E-DB9F-02B87768F5E4";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.7271885871887207;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutVeilOffshoot0Reach";
	rename -uid "AE95078C-7E4F-F288-F383-01B46995DD99";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot1At";
	rename -uid "5619B943-604B-FE02-5404-73866C74CA19";
	setAttr -s 2 ".i1[1]"  -0.233233;
createNode multDL -n "MaterialGutVeilOffshoot1At0";
	rename -uid "DA981FD2-3B4B-FB8D-9E08-629F668A67C2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot1Fan";
	rename -uid "688E920E-564A-2DC2-8084-0F83CEDC9753";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot1Delta";
	rename -uid "BC93C089-CF48-ED0B-5AD4-33AD5678FEEB";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot1Delta0";
	rename -uid "4C01D9C5-9444-9A78-F016-ABA9A8B97EE1";
	setAttr ".i2" 0.87421804994465757;
createNode multDL -n "MaterialGutVeilOffshoot1Delta1";
	rename -uid "2BC5DC8C-C844-0C36-68C2-F8ACD19E806F";
	setAttr ".i2" -0.53327301046624109;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot1Tangent";
	rename -uid "657E9475-234D-AB28-1140-0E8F37F8184B";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutVeilOffshoot1Tangent0";
	rename -uid "A936976F-2D47-7372-279E-FC9EFDCD847F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot1Across";
	rename -uid "58D28503-4C4F-95FF-5D04-58B0FABAB926";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot1Across0";
	rename -uid "E65E0A57-3D44-ECD0-265D-D784338BAACD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot1Across1";
	rename -uid "FC5E0D05-7045-3F13-0FF6-62B1C388F45E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutVeilOffshoot1Across2";
	rename -uid "6AA51E29-7B47-D90E-D565-1A8DA85061A5";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutVeilOffshoot1TipLimit";
	rename -uid "4280AE0E-E541-A1C3-7714-4592B9FCA321";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot1Tip";
	rename -uid "D0510B78-7147-206F-43DC-DCB59BEB7311";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49285703897476196;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50714296102523804;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutVeilOffshoot1EndLimit";
	rename -uid "9285FAB9-9A40-A5E3-4693-47AC7C463219";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot1End";
	rename -uid "A8D0DEF3-EB45-15D3-3E17-2D8A964EAD97";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68040937185287476;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutVeilOffshoot1Reach";
	rename -uid "A245B7BA-AD4C-5867-9F03-EDB68222114B";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot2At";
	rename -uid "A1D05F36-354D-B638-18DF-E69B8E3D2AB8";
	setAttr -s 2 ".i1[1]"  -0.34243011;
createNode multDL -n "MaterialGutVeilOffshoot2At0";
	rename -uid "AE16818A-144E-F586-BA0C-C3B09373D46A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot2Fan";
	rename -uid "447D2C37-1747-B42B-109D-ED8C78196E42";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot2Delta";
	rename -uid "E832A63E-B745-5804-1E46-D494AB54A8CE";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot2Delta0";
	rename -uid "DDF4EA97-6B49-59F3-E950-6FB939731006";
	setAttr ".i2" -1.0250846644445031;
createNode multDL -n "MaterialGutVeilOffshoot2Delta1";
	rename -uid "99AEB65D-DE40-2E3E-9630-0BB4F5FC1235";
	setAttr ".i2" 0.62530164531114685;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot2Tangent";
	rename -uid "A79DC456-7A48-C6F8-5C9D-1EA4516656B8";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutVeilOffshoot2Tangent0";
	rename -uid "35394271-9543-FE65-4901-75A21051A6AC";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot2Across";
	rename -uid "9CFEC04F-2249-C863-3D46-1B83BE00A49C";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot2Across0";
	rename -uid "7591AA25-BA46-6328-0110-D2A4AAA49DBF";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot2Across1";
	rename -uid "04B11FC4-634D-B927-ADD3-D19E750A1934";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutVeilOffshoot2Across2";
	rename -uid "A3AD510D-C849-EF76-8A6A-A59F31EB8538";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutVeilOffshoot2TipLimit";
	rename -uid "93ED6689-8F4D-E2AE-334A-7AB806554743";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot2Tip";
	rename -uid "500394ED-0541-26F8-789F-3786710688AE";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48872831463813782;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51127171516418457;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutVeilOffshoot2EndLimit";
	rename -uid "0D55E819-EC4E-AEAB-AA38-63862967570C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot2End";
	rename -uid "F4367D42-4349-5987-98D6-D4B59AA4527F";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70981049537658691;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutVeilOffshoot2Reach";
	rename -uid "03F3F9E6-F443-D714-3BF7-32B81ECEC8B6";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot3At";
	rename -uid "7DB12F0C-8D49-87F9-84F1-67A2A7B63274";
	setAttr -s 2 ".i1[1]"  -0.48281896;
createNode multDL -n "MaterialGutVeilOffshoot3At0";
	rename -uid "CE400521-3845-4E41-E399-DB903B7EE24A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot3Fan";
	rename -uid "22B0E713-BF4D-AC65-E661-9F9FF16EAB7E";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot3Delta";
	rename -uid "4A743F23-E945-257B-039B-B3A39E12F8C6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot3Delta0";
	rename -uid "920DF490-2345-1CFE-2FC1-298C2F3ECDC1";
	setAttr ".i2" 1.5100338212620534;
createNode multDL -n "MaterialGutVeilOffshoot3Delta1";
	rename -uid "5EC62B6D-C947-73E4-943E-96A7A99C08D9";
	setAttr ".i2" -0.92112063096985253;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot3Tangent";
	rename -uid "9B28A1A3-004F-34F1-5ED1-DF981B579666";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutVeilOffshoot3Tangent0";
	rename -uid "9830E784-E546-68DC-A635-B5A3D6B1CDDF";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot3Across";
	rename -uid "CF5FE49D-A346-A5E6-0925-3C9769DB1C32";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot3Across0";
	rename -uid "92188E9D-0347-740F-BD61-9B99B4F0DEBC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot3Across1";
	rename -uid "9DC3F835-DE4B-2075-1DF6-A9BB515DA8EB";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutVeilOffshoot3Across2";
	rename -uid "8C453B1D-E848-A64E-51E2-5EBAD48C81FF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutVeilOffshoot3TipLimit";
	rename -uid "856897B4-D149-8C30-6B20-E8ADF78D70D4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot3Tip";
	rename -uid "1B5C4A87-F745-A6AB-D156-659B283B8CFD";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48928254842758179;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51071745157241821;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutVeilOffshoot3EndLimit";
	rename -uid "28EFFFB2-FB43-4581-7CDC-699E1C0BA4BF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot3End";
	rename -uid "FDA61B55-524E-DEF0-D4FF-09A62AD48BF6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67309552431106567;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutVeilOffshoot3Reach";
	rename -uid "7E5B494B-2A43-54FD-1E5B-8ABACF6E5F28";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot4At";
	rename -uid "242B626E-8A47-11FA-BE81-6F84992C37F3";
	setAttr -s 2 ".i1[1]"  -0.6263507;
createNode multDL -n "MaterialGutVeilOffshoot4At0";
	rename -uid "3DD33B56-1C4A-A9A2-0304-1A9EFDC63106";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot4Fan";
	rename -uid "0620F6DC-BB4B-E507-C58E-358D9D9B4543";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot4Delta";
	rename -uid "C52EBC50-084F-96FB-7E3B-788819D14F1B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot4Delta0";
	rename -uid "98BC63D4-E143-B0DF-3339-219C16D03B5D";
	setAttr ".i2" -0.57557623061542329;
createNode multDL -n "MaterialGutVeilOffshoot4Delta1";
	rename -uid "1F7F87FF-8947-6F6C-9585-75A2DEBFE500";
	setAttr ".i2" 0.35110150067540818;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot4Tangent";
	rename -uid "D6AA75A2-5D4E-6913-7BE2-3DB2953BED6C";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutVeilOffshoot4Tangent0";
	rename -uid "A231892E-764E-23BD-65B0-EBBA17DF263A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot4Across";
	rename -uid "8055575E-9D49-3212-6C8E-678A7FA511F5";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot4Across0";
	rename -uid "1C79D83A-D046-6B51-66B0-CE9691EC25E1";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot4Across1";
	rename -uid "858797D5-EC46-2E5F-D524-1F8D7F4F8CC3";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutVeilOffshoot4Across2";
	rename -uid "315B641A-A74E-3709-1121-B3B9DCE34B02";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutVeilOffshoot4TipLimit";
	rename -uid "DB580AD8-484A-E4F4-A9AD-1C9255FCC5D6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot4Tip";
	rename -uid "1B7159A0-304B-E85D-186D-64BAB2D9A327";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48990753293037415;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51009243726730347;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutVeilOffshoot4EndLimit";
	rename -uid "3CA39A68-C04C-2D72-BA7F-FCA4ACF50050";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot4End";
	rename -uid "E9998D02-EB49-BAA4-BD06-C884E916130C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71075868606567383;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutVeilOffshoot4Reach";
	rename -uid "1F90BB29-0D45-244C-F61F-0398B038BF1F";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot5At";
	rename -uid "FA6E5E96-B14F-795D-AF88-9890B2FC5BE9";
	setAttr -s 2 ".i1[1]"  -0.75968689;
createNode multDL -n "MaterialGutVeilOffshoot5At0";
	rename -uid "96BDA521-C24E-1E98-8D20-7B85F8A77C66";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot5Fan";
	rename -uid "8D3571EA-7A46-14B2-EFC4-98B2250BED58";
createNode plusMinusAverage -n "MaterialGutVeilOffshoot5Delta";
	rename -uid "0D54C103-C64E-8E75-5521-09B27A8D21BF";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot5Delta0";
	rename -uid "7D5DEEF9-4848-5D85-724D-68A08A7D8D37";
	setAttr ".i2" 0.97347244019982893;
createNode multDL -n "MaterialGutVeilOffshoot5Delta1";
	rename -uid "C2C3BFEB-EE45-C9F6-183B-469C1ED39D7C";
	setAttr ".i2" -0.59381818852189561;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot5Tangent";
	rename -uid "49B549CB-6349-0F8D-7489-EAA0B249B6D7";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutVeilOffshoot5Tangent0";
	rename -uid "8F4D9F54-8349-0DD7-B963-148839DFA12A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutVeilOffshoot5Across";
	rename -uid "1969421A-534E-2DDA-6EC7-A88C3BD7CC7F";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutVeilOffshoot5Across0";
	rename -uid "2C83EF9A-274E-41EB-E38A-5F8825B6074E";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutVeilOffshoot5Across1";
	rename -uid "3551C110-AF41-BFC4-CCCA-36B4D370A330";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutVeilOffshoot5Across2";
	rename -uid "13D4F106-1E4D-EFD7-75B0-198293057986";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutVeilOffshoot5TipLimit";
	rename -uid "D1A7ACC0-BB41-25CA-E53C-C08F3A379E77";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot5Tip";
	rename -uid "738B95C6-3943-1BCA-0C50-7182E1DB228A";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4882989227771759;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51170104742050171;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutVeilOffshoot5EndLimit";
	rename -uid "2B959D24-F447-9E61-C27B-BF844892E8C2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilOffshoot5End";
	rename -uid "2EC3DE67-F245-6F9A-ED9F-E2A738517B43";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71127158403396606;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutVeilOffshoot5Reach";
	rename -uid "F05F611D-3640-D321-881A-29A1B0E70BB0";
createNode max -n "MaterialGutVeilFork";
	rename -uid "29D11E69-B744-67C5-CCF2-0CB3C191E9CF";
	setAttr -s 6 ".i";
	setAttr -s 6 ".i";
createNode max -n "MaterialGutVeilTree";
	rename -uid "3B230E27-1A41-53E7-CC93-E7A54517C82E";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialGutVeilMembrane";
	rename -uid "7862BE90-7C4C-A819-E8B0-1D9AE5472E0C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGutVeilMembraneMatrix";
	rename -uid "CF4B7211-034C-BF90-C3D8-2BBEEB784EF9";
	setAttr ".re" -type "float2" 18 5 ;
	setAttr ".of" -type "float2" 0.9662323 0.037139893 ;
	setAttr ".r" 19;
createNode plusMinusAverage -n "MaterialGutVeilThreads";
	rename -uid "FE0BA743-7745-6180-FF98-6CB8E1427E11";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutVeilThreads0";
	rename -uid "6C28CFC6-5644-E65F-C150-72A64F5138EA";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialGutVeilThreads1";
	rename -uid "FD27056D-7646-4F88-DBDF-CFB06C88E38C";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialGutVeilAdherentLimit";
	rename -uid "BC7DEB10-EE48-F9E4-B715-5593F0656020";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilAdherent";
	rename -uid "0FF92B10-7447-EEBC-4EFF-D68D4DEF432C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialGutVeilIslands";
	rename -uid "C560956B-6246-D8D0-DF8F-1D99FED66FD8";
createNode plusMinusAverage -n "MaterialGutVeilVeil";
	rename -uid "4590FC7A-F84F-6A7F-8FFC-6CB41E54B969";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialGutVeilVeil0";
	rename -uid "2AA9BF05-A148-6CE7-4323-93880D86A38F";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialGutVeilVeil1";
	rename -uid "CFC20C20-7645-0AB6-CEE1-F980C7FFDBC2";
	setAttr ".i2" -0.356;
createNode multDL -n "MaterialGutVeilVeil2";
	rename -uid "B2AD0AE7-0B42-A810-F31E-DA9921287CF1";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialGutVeilVeil3";
	rename -uid "FF5EB83A-FC48-0A2C-5B76-35B2C5D9CE44";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialGutVeilVeil4";
	rename -uid "A0D4F358-604E-4F77-263F-11B85DB7FD35";
	setAttr ".i2" 0.107;
createNode plusMinusAverage -n "MaterialGutVeilAbove";
	rename -uid "2AC2933C-C044-2B52-7EE8-5FA212B2B4D7";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialGutVeilAbove0";
	rename -uid "49A26A2C-0641-84DA-CE35-30A44A187BCC";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialGutVeilAbove1";
	rename -uid "DA498F44-7E49-76C0-FE29-809666290208";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialGutVeilAbove2";
	rename -uid "D92D89FB-6848-4199-2549-AE842AF1E122";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialGutVeilAbove3";
	rename -uid "DE970A22-0741-87A3-EB8B-90A2213E20FE";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialGutVeilAbove4";
	rename -uid "7F7A885B-824E-83D2-51D3-47A97BEF1299";
	setAttr ".i2" 0.092019999999999991;
createNode multDL -n "MaterialGutVeilAbove5";
	rename -uid "D30F83F5-104E-3FF9-CB90-959943BD32B7";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialGutVeilWetness";
	rename -uid "E761AEE2-C247-A8E8-A504-E5984A8415FA";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialGutVeilWetness0";
	rename -uid "89CBF856-564F-C418-3EDE-BA80AEB4EA9B";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialGutVeilWetness1";
	rename -uid "E7C00A18-284A-9FE7-8193-1DA024501B26";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialGutVeilWetness2";
	rename -uid "6F1D4737-6D49-5BD9-14E4-05A2F554C5C8";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialGutVeilWetness3";
	rename -uid "E4B2D798-9141-48AA-A43B-75AACFC1B821";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialGutVeilWetness4";
	rename -uid "FF2434AB-7C41-12B6-5DDD-1CABF7E59059";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialGutVeilColourInputLimit";
	rename -uid "F130B195-984A-E4DC-5733-D6AD59B9A387";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialGutVeilReliefInputLimit";
	rename -uid "944058CF-AB4E-E46E-CF96-14AFBF1A26F9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialGutVeilFinishInputLimit";
	rename -uid "FC1F37BC-0B49-B354-F5E9-6D811F40C891";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutVeilBody";
	rename -uid "0AFA7170-774C-1E2C-22DA-21AA887F04B3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.18447499 0.034339808 0.022173885 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.45078579 0.17788842 0.12213878 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.68668532 0.31854677 0.2195262 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.8796224 0.7011019 0.54572445 ;
createNode ramp -n "MaterialGutVeilFinish";
	rename -uid "C74243D0-214E-808D-CCD6-B9AFF3CE0E55";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.43099999 0.43099999 0.43099999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.27900001 0.27900001 0.27900001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.127 0.127 0.127 ;
createNode ramp -n "MaterialGutVeilFieldSection";
	rename -uid "ACE1618E-6348-83A4-E94E-DA958EF9C269";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialGutVeil";
	rename -uid "A8788068-E749-5ECB-9878-B896CD040034";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0112 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 7.438 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.877 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.096 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3940000534057617;
	setAttr ".specular_anisotropy" 0.18799999356269836;
	setAttr ".transmission" 0.47999998927116394;
	setAttr ".transmission_depth" 0.023000000000000003;
	setAttr ".subsurface" 0.32100000977516174;
	setAttr ".subsurface_scale" 0.046700000000000005;
	setAttr ".coat" 0.17100000381469727;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [2.4, 1.8, 0.0112], \"componentUuid\": \"14a00d3e-e90f-543e-8e92-2cc70dbb32e0\", \"composition\": \"Slippery outer sheet and branching traces\", \"depthCm\": 0.0112, \"digest\": \"fa793de37aa9a8a586290fa7b8e9aa1891316ee4d55a1f142abfa2fbf46bd393\", \"domain\": \"surfaceHeight\", \"evidence\": \"Outer membrane over two orientations of smooth muscle. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Serosa\", \"fineMm\": 0.096, \"finish\": \"Thin warm grey membrane over darker branches\", \"heightCm\": 1.8, \"high\": 0.431, \"ior\": 1.394, \"key\": \"GutVeil\", \"largeMm\": 7.438, \"layerUuid\": \"608b1c1b-6d40-5f4c-a3d3-dd8368aac418\", \"liquid\": false, \"low\": 0.127, \"midMm\": 1.877, \"name\": \"Small intestine, outer serosa\", \"objectUuid\": \"de92cfd6-dea3-58ee-a7bb-6ebd8ddc1817\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Exterior of the outer smooth muscle\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 19, \"aspect\": 1.55, \"axisWidth\": 0.018, \"contact\": {\"chartMm\": [24, 18], \"componentUuid\": \"d32a9cf9-a19b-547e-9a54-b7658af7be64\", \"frame\": \"Sleeve\", \"grainUuid\": \"0d1657a1-f878-571b-ae77-8e2ea58f9aec\", \"key\": \"LongCoat\", \"layerUuid\": \"72b8c474-7d95-5109-928e-b81d9c710997\", \"mate\": \"outer\", \"nMm\": [-0.34, 0], \"normal\": \"+N\", \"objectUuid\": \"de92cfd6-dea3-58ee-a7bb-6ebd8ddc1817\", \"originMm\": [0, 0, 0], \"peerUuid\": null, \"scope\": \"Longitudinal serosal bearing\", \"seat\": \"plan\", \"uuid\": \"622d47ba-8f7e-5a9d-bc74-3198c25fb8b5\", \"uvMm\": [0, 0, 24, 18], \"verified\": false}, \"count\": 6, \"fat\": 0.107, \"ratio\": 2.78, \"solidTransmission\": {\"amount\": 0.48, \"referenceMm\": 0.23}, \"strength\": 0.356, \"vertical\": false, \"warp\": 0.158}, \"seat\": \"ed2ab903-1135-58bb-91b7-5e4eb72ec568\", \"side\": 1, \"support\": {\"asset\": \"LongCoat\", \"book\": \"Sleeve\", \"digest\": \"b91c0f9e56b1b735071195f37d5154bef4123d1b04175c9c164a26c067405c54\", \"kind\": \"contact\", \"uuid\": \"622d47ba-8f7e-5a9d-bc74-3198c25fb8b5\"}}, \"process\": \"study_organ_veil\", \"runs\": 6, \"settings\": {\"anisotropy\": 0.188, \"coat\": 0.171, \"subsurface\": 0.321, \"subsurfaceMm\": 0.467}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/23-5-the-small-and-large-intestines\", \"https://pathology.oit.duke.edu/PATHOL725/GItract/GItract-annotated.html\"], \"structure\": \"Parallel connective strands bend around vessels\", \"tones\": [\"773429\", \"b37562\", \"d89981\", \"f1dac3\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"243b1dd2-98d3-5fe3-b285-470b53ef5da2\", \"warpFraction\": 0.158, \"widthCm\": 2.4}");
createNode bump2d -n "MaterialGutVeilImpression";
	rename -uid "B0AA78D2-0140-E420-6268-C9B7226BD5C5";
	setAttr ".bd" 0.01119999960064888;
createNode shadingEngine -n "MaterialGutVeilCasting";
	rename -uid "271AB70F-6248-C682-EB8A-F58C49159C0E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "00A00BD6-E949-3849-FD11-10A61053BD59";
createNode polyCube -n "polyCube1";
	rename -uid "1DC915D3-8F4A-4D24-9FC2-1F8E3C23DEB3";
	setAttr ".w" 2.4;
	setAttr ".h" 0.396;
	setAttr ".d" 1.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel1";
	rename -uid "F13B6335-F745-6592-91BA-0598C8032608";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialGutVeilRead";
	rename -uid "737AF743-694B-EA9A-19BC-E2B53FCC357A";
	setAttr ".i1" -type "float3" 0.4495596 0.26744995 1 ;
createNode ramp -n "MaterialGutBeadsBreadth";
	rename -uid "82E288FF-F14E-08B8-9FDA-8EAA0487E379";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGutBeadsBreadthFrame";
	rename -uid "735C2AC0-1448-6F14-B517-0DB84E5CBF9A";
createNode ramp -n "MaterialGutBeadsLength";
	rename -uid "6A83DAAA-0245-27DB-5134-A59E6C04E063";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialGutBeadsLengthFrame";
	rename -uid "E36DC110-DC43-B937-06B3-4D8DA5ABD7A0";
createNode noise -n "MaterialGutBeadsLobularShape";
	rename -uid "201470AA-DA4C-2849-2134-5C9B2A094CEF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGutBeadsLobularShapeMatrix";
	rename -uid "FB268B4A-1D40-6153-BA1C-74A7EB4405EC";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.56860352 0.93026733 ;
	setAttr ".r" -38;
createNode noise -n "MaterialGutBeadsFlank";
	rename -uid "8E624DE9-BF49-D399-1515-268D55F712F1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGutBeadsFlankMatrix";
	rename -uid "9F0254F4-EC4B-0E83-91AB-E883CF528742";
	setAttr ".re" -type "float2" 14 9 ;
	setAttr ".of" -type "float2" 0.92767334 0.64703369 ;
	setAttr ".r" 38;
createNode noise -n "MaterialGutBeadsIslets";
	rename -uid "FC021470-1E4F-203B-CFE6-E999912F3049";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGutBeadsIsletsMatrix";
	rename -uid "A9CF1FB1-8948-835A-659D-2A80BF1C04FF";
	setAttr ".re" -type "float2" 114 71 ;
	setAttr ".of" -type "float2" 0.86653137 0.38517761 ;
createNode noise -n "MaterialGutBeadsSurface";
	rename -uid "A9AECC5E-7842-9299-E144-C5A2E3465331";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialGutBeadsSurfaceMatrix";
	rename -uid "26132C8E-144F-B4DD-3CAA-24B4398DF230";
	setAttr ".re" -type "float2" 47 7 ;
	setAttr ".of" -type "float2" 0.072357178 0.5692749 ;
	setAttr ".r" -38;
createNode clamp -n "MaterialGutBeadsSpineCurveLimit";
	rename -uid "AB447017-3F46-B003-987E-AEA4D7F32AC9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsSpineCurve";
	rename -uid "D4B9FA45-5841-D02C-2F7E-BFB886A29C9E";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.7988168 0.7988168 0.7988168 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.54923213 0.54923213 0.54923213 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.39478561 0.39478561 0.39478561 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.34939903 0.34939903 0.34939903 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.33594617 0.33594617 0.33594617 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.319599 0.319599 0.319599 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.32000858 0.32000858 0.32000858 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.36762911 0.36762911 0.36762911 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.47345334 0.47345334 0.47345334 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.61628771 0.61628771 0.61628771 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.7379207 0.7379207 0.7379207 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.75918531 0.75918531 0.75918531 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.63959879 0.63959879 0.63959879 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.44568753 0.44568753 0.44568753 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.30674374 0.30674374 0.30674374 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.25192094 0.25192094 0.25192094 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.20850459 0.20850459 0.20850459 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.22285575 0.22285575 0.22285575 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.42818001 0.42818001 0.42818001 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.74766266 0.74766266 0.74766266 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.9443804 0.9443804 0.9443804 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.9337126 0.9337126 0.9337126 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.81806892 0.81806892 0.81806892 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.70214087 0.70214087 0.70214087 ;
createNode plusMinusAverage -n "MaterialGutBeadsMeander";
	rename -uid "926A402F-944F-6465-5C37-27BC8545297F";
	setAttr -s 3 ".i1[2]"  -0.1235;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsMeander0";
	rename -uid "397C0520-CA4A-EE8F-B7C8-54A8C4DC963D";
	setAttr ".i2" 0.16302;
createNode multDL -n "MaterialGutBeadsMeander1";
	rename -uid "32FC3FE3-0D4D-58BE-76D3-258F60532357";
	setAttr ".i2" 0.08398;
createNode plusMinusAverage -n "MaterialGutBeadsMidline";
	rename -uid "55BAD37D-6C48-41EA-0177-1C90B55961D7";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsMidline0";
	rename -uid "83019EE8-074E-1D06-0876-E9B2DFC42F24";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialGutBeadsMidline1";
	rename -uid "A11C09EB-8C43-7827-7276-5EADDAF7D735";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutBeadsFromMain";
	rename -uid "80A46B7F-FD48-9D7E-31A6-728FA8806FBD";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsFromMain0";
	rename -uid "659E60BE-4E42-535F-7FD9-CC86EE6CBBFA";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsFromMain1";
	rename -uid "7C3EBC80-8D49-BDA0-AC67-55A6E329A5AC";
	setAttr ".i2" -1;
createNode clamp -n "MaterialGutBeadsCentralLimit";
	rename -uid "81F55105-DB46-6A2F-0966-488A9403151A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsCentral";
	rename -uid "09DC7EE1-DA47-F038-CF36-A08E89ADE91B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47600001096725464;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52399998903274536;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot0At";
	rename -uid "F569D4EC-9747-5D3B-B8F2-E59CC02B2922";
	setAttr -s 2 ".i1[1]"  -0.078498751;
createNode multDL -n "MaterialGutBeadsOffshoot0At0";
	rename -uid "325CBE05-534F-8A83-7B3A-CB896FFD21BA";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot0Fan";
	rename -uid "ED58054F-A54A-83B7-E608-43AB02779CB8";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot0Delta";
	rename -uid "58214717-3B4B-0630-CE16-08B8ADDAB244";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot0Delta0";
	rename -uid "CF672408-3E40-4768-2716-82828720C4AB";
	setAttr ".i2" -0.97653292538579994;
createNode multDL -n "MaterialGutBeadsOffshoot0Delta1";
	rename -uid "A717C103-984F-D4C6-F00C-6ABAD36EB64B";
	setAttr ".i2" 0.59568508448533797;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot0Tangent";
	rename -uid "870B87A4-B045-8908-E7F9-94B097F385E3";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutBeadsOffshoot0Tangent0";
	rename -uid "51108ED7-D24B-800F-3880-389540A358F3";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot0Across";
	rename -uid "2ABD0A22-5748-2FAB-19DF-61BABE97BE61";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot0Across0";
	rename -uid "51437AC8-D847-B16B-7F62-1E8FE9377936";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot0Across1";
	rename -uid "0B5C0476-3B4D-AE64-E204-A68547D0C173";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutBeadsOffshoot0Across2";
	rename -uid "233ED349-294B-1E13-4197-039AF22CEFD5";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutBeadsOffshoot0TipLimit";
	rename -uid "45008EB7-604A-13C1-9571-1588448F7162";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot0Tip";
	rename -uid "122EA0F1-654A-2ECD-B4BE-39AEFE31B6C5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48368456959724426;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51631546020507812;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutBeadsOffshoot0EndLimit";
	rename -uid "45E187AF-EF41-C6ED-D103-7987EDB35BF1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot0End";
	rename -uid "E2E9D0F7-8A48-C589-2D48-6CA89CF17ADC";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68535465002059937;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutBeadsOffshoot0Reach";
	rename -uid "C6C63E7D-AC48-87F3-7BA3-D1B47A210584";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot1At";
	rename -uid "98E18A6E-F64B-6C77-E6FC-F2B278135A26";
	setAttr -s 2 ".i1[1]"  -0.31102082;
createNode multDL -n "MaterialGutBeadsOffshoot1At0";
	rename -uid "0F12C5FD-3843-D716-BA0C-B88F74017043";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot1Fan";
	rename -uid "AA3D9B5D-0A46-3B06-F675-75A4C8F4BF37";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot1Delta";
	rename -uid "4615D014-EE43-F48D-ABA6-33BDD04BDF37";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot1Delta0";
	rename -uid "897C96B3-F449-4C62-1A40-BDA7F06562DA";
	setAttr ".i2" 1.1342081436237033;
createNode multDL -n "MaterialGutBeadsOffshoot1Delta1";
	rename -uid "6473AF2B-784B-9FC7-4DAF-2192B250669C";
	setAttr ".i2" -0.69186696761045896;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot1Tangent";
	rename -uid "207BE2E9-6144-9C8C-0A5E-0B9B1E5D2126";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutBeadsOffshoot1Tangent0";
	rename -uid "DE9BC9C7-4B4E-266A-7220-3E93F62C7C6C";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot1Across";
	rename -uid "9E68D6A1-454F-C6A8-DDEF-0E9D63484946";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot1Across0";
	rename -uid "1E267871-E946-F661-2E19-1B9004C8C8FD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot1Across1";
	rename -uid "90751B6A-2148-D4AC-9C16-298EDACA9A8F";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutBeadsOffshoot1Across2";
	rename -uid "6BF38A16-AF44-BC3C-C1CD-4885BC75C92B";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutBeadsOffshoot1TipLimit";
	rename -uid "4F97A14F-9F47-37DE-2501-6EAC0A6F897C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot1Tip";
	rename -uid "35806801-5F4D-1A69-E912-D89452580195";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48853546380996704;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51146453619003296;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutBeadsOffshoot1EndLimit";
	rename -uid "59E495FD-8241-7783-3CCC-EFB8F1D2CFC1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot1End";
	rename -uid "61AC3776-7C41-4A71-5523-8EB5B6F8409C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72329419851303101;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutBeadsOffshoot1Reach";
	rename -uid "F1DA77E6-354E-3508-B28F-A8B78E135DFD";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot2At";
	rename -uid "28F4F04F-984F-FCAD-F4FA-C3A7A16D990B";
	setAttr -s 2 ".i1[1]"  -0.53013521;
createNode multDL -n "MaterialGutBeadsOffshoot2At0";
	rename -uid "B832AB92-BF4D-CB3D-6B09-9BBA52B4573D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot2Fan";
	rename -uid "2EB80109-1E45-3F95-33F4-858BCCBD166A";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot2Delta";
	rename -uid "23938A4C-254C-E340-760C-F9ACF1161D44";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot2Delta0";
	rename -uid "536C2585-2B4A-51A9-20E0-6882D434619E";
	setAttr ".i2" -1.0653637700283738;
createNode multDL -n "MaterialGutBeadsOffshoot2Delta1";
	rename -uid "A07E2CB0-674E-AC28-44CC-6C854428CED9";
	setAttr ".i2" 0.64987189971730797;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot2Tangent";
	rename -uid "0DD4AF9C-CC4D-A72C-8F71-D5918A328364";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutBeadsOffshoot2Tangent0";
	rename -uid "A4D0C6F8-9B4D-644C-C0A2-3996837D86E4";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot2Across";
	rename -uid "8E56149B-7C43-FB2C-8963-91BB20F78FCE";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot2Across0";
	rename -uid "A8F98C65-8940-8B52-CC80-8C8CC1EB7DF8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot2Across1";
	rename -uid "11C35C60-3B46-6A55-217A-B8900BEAF4ED";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutBeadsOffshoot2Across2";
	rename -uid "A7A03F78-D740-E4AA-44AE-01AC0209F56D";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutBeadsOffshoot2TipLimit";
	rename -uid "174679B0-6940-8739-5F7F-4782E715A246";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot2Tip";
	rename -uid "A8E04ADD-3946-93E8-A572-72AFF676EBB5";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49152413010597229;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50847584009170532;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutBeadsOffshoot2EndLimit";
	rename -uid "46B483D0-D047-B30E-2011-CBAF2C72FA46";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot2End";
	rename -uid "CFC78508-1442-3F6D-4903-348977CD2456";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72674834728240967;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutBeadsOffshoot2Reach";
	rename -uid "83400FA3-FD43-5584-6917-49B0FAFFABEF";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot3At";
	rename -uid "FACCDAA6-CB4A-C8E0-B15E-38B4566DC19A";
	setAttr -s 2 ".i1[1]"  -0.77598339;
createNode multDL -n "MaterialGutBeadsOffshoot3At0";
	rename -uid "E0E4B746-9E4B-AAB8-4178-0BB9D7A74155";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot3Fan";
	rename -uid "3BF24C45-6B48-CDD7-EA59-56BCC2748632";
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot3Delta";
	rename -uid "81AF6DD6-ED48-EB50-0CE2-E6B109F685EA";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot3Delta0";
	rename -uid "346820EB-FE46-76A5-710A-8986ADC2A02D";
	setAttr ".i2" 0.72141222989206688;
createNode multDL -n "MaterialGutBeadsOffshoot3Delta1";
	rename -uid "29C4EE46-ED4A-5306-2176-D3A96E54524B";
	setAttr ".i2" -0.44006146023416076;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot3Tangent";
	rename -uid "FB77DE98-ED47-0D18-CEA0-33BC05BDAA1F";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialGutBeadsOffshoot3Tangent0";
	rename -uid "EE71E373-E840-520E-FE40-C8A3B96119F5";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialGutBeadsOffshoot3Across";
	rename -uid "7A7B64F0-1042-62F1-D316-AEA9B65255BB";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialGutBeadsOffshoot3Across0";
	rename -uid "71E09BDF-784D-BB86-8126-F3B17D994908";
	setAttr ".i2" 1;
createNode multDL -n "MaterialGutBeadsOffshoot3Across1";
	rename -uid "21C9705C-9447-B039-EA6F-708B432854FB";
	setAttr ".i2" -1;
createNode multDL -n "MaterialGutBeadsOffshoot3Across2";
	rename -uid "FD3E5C54-3442-07A3-C787-BF84251A8821";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialGutBeadsOffshoot3TipLimit";
	rename -uid "992E0BA6-594E-8BE0-F85C-398D30B8C8C9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot3Tip";
	rename -uid "5E620F78-7844-BF7E-AA22-B58872A680AB";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49055939912796021;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50944060087203979;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialGutBeadsOffshoot3EndLimit";
	rename -uid "A772E354-4D49-0BEB-B445-C99F791F9F5B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsOffshoot3End";
	rename -uid "8A2E3F5D-0449-6487-4A4D-F0A100B5D6F3";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.7285606861114502;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialGutBeadsOffshoot3Reach";
	rename -uid "6F6C68A1-0440-752E-5DE8-6296DF84D5E7";
createNode max -n "MaterialGutBeadsFork";
	rename -uid "3AF152F9-594F-AEB6-8225-30B632EC5329";
	setAttr -s 4 ".i";
	setAttr -s 4 ".i";
createNode max -n "MaterialGutBeadsTree";
	rename -uid "A6AA497F-344C-40CD-7986-A3A3CF083FEF";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialGutBeadsMembrane";
	rename -uid "26ED21B5-024B-DB0A-D582-EF8BE3E8CCF6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialGutBeadsMembraneMatrix";
	rename -uid "8D6EAC86-FF41-C967-28FE-0A90FF42E635";
	setAttr ".re" -type "float2" 20 7 ;
	setAttr ".of" -type "float2" 0.73754883 0.25248718 ;
	setAttr ".r" -38;
createNode plusMinusAverage -n "MaterialGutBeadsThreads";
	rename -uid "F64CAB44-9A49-E6C1-22B8-91A8821A085F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialGutBeadsThreads0";
	rename -uid "E641F7B8-DA43-F6CA-227E-6E8ABF32AA12";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialGutBeadsThreads1";
	rename -uid "D7D08F35-7A4C-A8B7-1FEA-E6ADC3EAA4EB";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialGutBeadsAdherentLimit";
	rename -uid "6CBCC371-1D49-6435-B947-7D8727977215";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsAdherent";
	rename -uid "175178B6-B942-AA0E-115A-F3AA1F546720";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialGutBeadsIslands";
	rename -uid "A6757B5E-C547-3451-0938-2F9B9DD379FD";
createNode plusMinusAverage -n "MaterialGutBeadsVeil";
	rename -uid "16F05A54-D84F-B10B-1793-D5891081B019";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialGutBeadsVeil0";
	rename -uid "9CCFE605-6D49-F05C-3F3C-258177D597FA";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialGutBeadsVeil1";
	rename -uid "8FEE1CB9-2143-A440-1166-BB99CE079E52";
	setAttr ".i2" -0.473;
createNode multDL -n "MaterialGutBeadsVeil2";
	rename -uid "D2D87B5C-7749-0F70-20FF-97822DD9C3D2";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialGutBeadsVeil3";
	rename -uid "272A4100-C74D-D062-9250-B2939408BBF9";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialGutBeadsVeil4";
	rename -uid "7DA9EED2-E942-9ABA-B323-41953CA20271";
	setAttr ".i2" 0.491;
createNode plusMinusAverage -n "MaterialGutBeadsAbove";
	rename -uid "96051303-6A45-B9D4-BE06-FB9753183B62";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialGutBeadsAbove0";
	rename -uid "E584BD26-1F4E-B245-F717-01AB350A0A3D";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialGutBeadsAbove1";
	rename -uid "9222048F-2249-5686-D068-E3A2D6C3126C";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialGutBeadsAbove2";
	rename -uid "52B3EB07-194B-DC33-4CEA-46B29C777EEE";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialGutBeadsAbove3";
	rename -uid "8F32AB9F-8547-F93D-8DB8-F4B45297AD31";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialGutBeadsAbove4";
	rename -uid "80F792B0-FE43-EE05-ECD3-90AD449C903A";
	setAttr ".i2" 0.42225999999999997;
createNode multDL -n "MaterialGutBeadsAbove5";
	rename -uid "FA70C7D9-7B4E-0782-80A2-34B9E505A890";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialGutBeadsWetness";
	rename -uid "2033032D-7246-255B-D4EB-8DB19F85A891";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialGutBeadsWetness0";
	rename -uid "EEADA819-FD48-FC0E-9F92-E9B98D702E19";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialGutBeadsWetness1";
	rename -uid "88ABFF2F-AC4A-5703-4930-268018AF7C66";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialGutBeadsWetness2";
	rename -uid "FE074115-EF48-D2C3-8D66-03B4EECB6937";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialGutBeadsWetness3";
	rename -uid "D6FC045A-2346-B09D-95BA-DC80D4014157";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialGutBeadsWetness4";
	rename -uid "FA48D9C0-D94B-3428-1C8A-52991A448E5A";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialGutBeadsColourInputLimit";
	rename -uid "2F8A7AB0-0D4E-E656-000F-168D3D74365C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialGutBeadsReliefInputLimit";
	rename -uid "1806D755-464B-46F5-7973-07837D109828";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialGutBeadsFinishInputLimit";
	rename -uid "4F3C26FF-5649-89B7-B923-EDB591A8C6B2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialGutBeadsBody";
	rename -uid "2FF5F2CE-164D-8F0D-DEE5-18B8BEAB8E22";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.2663556 0.052860647 0.027320892 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.48514995 0.14995979 0.066625938 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.7529422 0.41254261 0.18782078 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.88792312 0.66538727 0.38642943 ;
createNode ramp -n "MaterialGutBeadsFinish";
	rename -uid "DAEEDDAF-E145-F1C6-D054-348257B67828";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.47799999 0.47799999 0.47799999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.33500001 0.33500001 0.33500001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.192 0.192 0.192 ;
createNode ramp -n "MaterialGutBeadsFieldSection";
	rename -uid "03166BEF-474A-C2F4-AE01-7FBD72506D76";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialGutBeads";
	rename -uid "895BC8DF-B442-0EEA-55D4-07AE9639AA6C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0713 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 8.438 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.661 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.211 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437000036239624;
	setAttr ".specular_anisotropy" 0.12200000137090683;
	setAttr ".subsurface" 0.44299998879432678;
	setAttr ".subsurface_scale" 0.1075;
	setAttr ".coat" 0.14699999988079071;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [2.4, 1.8, 0.0713], \"componentUuid\": \"372415e3-e764-549f-a1ba-167fed4ee5f3\", \"composition\": \"Uneven yellow nodules in connective tissue\", \"depthCm\": 0.0713, \"digest\": \"3f5f95010153e2938d13f6295cfc2a8fbe41e288e8d7051c0481a05c9a4cece9\", \"domain\": \"surfaceHeight\", \"evidence\": \"The mesentery surrounds vessels and attaches at one border. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Mesenteric fold\", \"fineMm\": 0.211, \"finish\": \"Straw and ochre interruptions with a translucent red fringe\", \"heightCm\": 1.8, \"high\": 0.478, \"ior\": 1.437, \"key\": \"GutBeads\", \"largeMm\": 8.438, \"layerUuid\": \"aed6fdf4-f817-57da-b1cc-a1bbc4942161\", \"liquid\": false, \"low\": 0.192, \"midMm\": 1.661, \"name\": \"Small intestine, fat at the attached border\", \"objectUuid\": \"de92cfd6-dea3-58ee-a7bb-6ebd8ddc1817\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"At the attached rather than the free edge of the bowel\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": -38, \"aspect\": 1.445, \"axisWidth\": 0.024, \"contact\": {\"chartMm\": [24, 18], \"componentUuid\": \"d32a9cf9-a19b-547e-9a54-b7658af7be64\", \"frame\": \"Sleeve\", \"grainUuid\": \"0d1657a1-f878-571b-ae77-8e2ea58f9aec\", \"key\": \"LongCoat\", \"layerUuid\": \"72b8c474-7d95-5109-928e-b81d9c710997\", \"mate\": \"outer\", \"nMm\": [-0.34, 0], \"normal\": \"+N\", \"objectUuid\": \"de92cfd6-dea3-58ee-a7bb-6ebd8ddc1817\", \"originMm\": [0, 0, 0], \"peerUuid\": null, \"scope\": \"Longitudinal serosal bearing\", \"seat\": \"plan\", \"uuid\": \"622d47ba-8f7e-5a9d-bc74-3198c25fb8b5\", \"uvMm\": [0, 0, 24, 18], \"verified\": false}, \"count\": 4, \"fat\": 0.491, \"ratio\": 2.186, \"strength\": 0.473, \"vertical\": true, \"warp\": 0.247}, \"seat\": \"67779ccc-add0-5e8a-9321-23bae518a094\", \"side\": 1, \"support\": {\"asset\": \"LongCoat\", \"book\": \"Sleeve\", \"digest\": \"b91c0f9e56b1b735071195f37d5154bef4123d1b04175c9c164a26c067405c54\", \"kind\": \"contact\", \"uuid\": \"622d47ba-8f7e-5a9d-bc74-3198c25fb8b5\"}}, \"process\": \"study_organ_vascular\", \"runs\": 4, \"settings\": {\"anisotropy\": 0.122, \"coat\": 0.147, \"subsurface\": 0.443, \"subsurfaceMm\": 1.075}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/23-5-the-small-and-large-intestines\"], \"structure\": \"Tapering branches between fat islands\", \"tones\": [\"8d412e\", \"b96c49\", \"e1ac78\", \"f2d5a7\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"c4849d73-9488-5204-a4a0-269709349002\", \"warpFraction\": 0.247, \"widthCm\": 2.4}");
createNode bump2d -n "MaterialGutBeadsImpression";
	rename -uid "94256350-E540-FCA9-8C78-F28DE0F9CED8";
	setAttr ".bd" 0.071299999952316284;
createNode shadingEngine -n "MaterialGutBeadsCasting";
	rename -uid "D74BEF18-8649-86C7-9B0E-AC88709CE25F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "125AD01C-1B44-04BA-6B4E-249655A34B93";
createNode polyCube -n "polyCube2";
	rename -uid "01D3DB86-1047-57E3-2753-AB8080E97BB2";
	setAttr ".w" 2.4;
	setAttr ".h" 0.396;
	setAttr ".d" 1.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel2";
	rename -uid "322B7709-9D47-C8C5-B341-C0AA4BB9EF7F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialGutBeadsRead";
	rename -uid "24A1D134-A246-D16B-C191-E8800A33C020";
	setAttr ".i1" -type "float3" 0.47949627 0.192 1 ;
createNode ramp -n "MaterialVentricularVeilBreadth";
	rename -uid "C7CC0410-0349-811E-E251-16B8EDA418C3";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialVentricularVeilBreadthFrame";
	rename -uid "3A10A7B0-B844-F9DD-B470-24B1349A792B";
createNode ramp -n "MaterialVentricularVeilLength";
	rename -uid "6150C82A-B14F-F057-1331-E1B627B04B97";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialVentricularVeilLengthFrame";
	rename -uid "A8108A06-DB48-27CF-A784-129541E9FD8B";
createNode noise -n "MaterialVentricularVeilLobularShape";
	rename -uid "A2237926-8544-DB31-E0D2-C2A9B38EFFC6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialVentricularVeilLobularShapeMatrix";
	rename -uid "2EA99163-1A4B-512A-FFA1-3C993F5615E2";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.61083984 0.5342865 ;
	setAttr ".r" 14;
createNode noise -n "MaterialVentricularVeilFlank";
	rename -uid "BA4329C8-3043-36CB-726B-F4BA244BC3E7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialVentricularVeilFlankMatrix";
	rename -uid "F5FB56AC-0348-1CB0-36BD-EF8210EA69A5";
	setAttr ".re" -type "float2" 21 13 ;
	setAttr ".of" -type "float2" 0.34959412 0.57981873 ;
	setAttr ".r" -14;
createNode noise -n "MaterialVentricularVeilIslets";
	rename -uid "EE740F93-D442-1E81-3BCD-73A07566D4F6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialVentricularVeilIsletsMatrix";
	rename -uid "C3EEE1E9-4D43-C655-48C6-2DB0F048C76E";
	setAttr ".re" -type "float2" 245 153 ;
	setAttr ".of" -type "float2" 0.28068542 0.98295593 ;
createNode noise -n "MaterialVentricularVeilSurface";
	rename -uid "69554CBD-C247-4A84-54ED-70BE556EE8E2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialVentricularVeilSurfaceMatrix";
	rename -uid "77B29D73-8443-C06C-67C5-1688F908B095";
	setAttr ".re" -type "float2" 51 8 ;
	setAttr ".of" -type "float2" 0.027755737 0.46333313 ;
	setAttr ".r" 14;
createNode clamp -n "MaterialVentricularVeilSpineCurveLimit";
	rename -uid "E528ED53-514B-3190-92C6-819E1E328B7D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilSpineCurve";
	rename -uid "86DF915C-B84A-B613-1553-AD9CFE87E135";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.34433588 0.34433588 0.34433588 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.46923846 0.46923846 0.46923846 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.64374477 0.64374477 0.64374477 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.79895461 0.79895461 0.79895461 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.85216147 0.85216147 0.85216147 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.77420318 0.77420318 0.77420318 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.6329205 0.6329205 0.6329205 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.50223655 0.50223655 0.50223655 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.34116331 0.34116331 0.34116331 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.12181996 0.12181996 0.12181996 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.015370168 0.015370168 0.015370168 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.177076 0.177076 0.177076 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.47661823 0.47661823 0.47661823 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.69072658 0.69072658 0.69072658 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.77355582 0.77355582 0.77355582 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.80224681 0.80224681 0.80224681 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.82135081 0.82135081 0.82135081 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.814394 0.814394 0.814394 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.75137228 0.75137228 0.75137228 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.62320995 0.62320995 0.62320995 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.45215875 0.45215875 0.45215875 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.29302943 0.29302943 0.29302943 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.22001117 0.22001117 0.22001117 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.27914822 0.27914822 0.27914822 ;
createNode plusMinusAverage -n "MaterialVentricularVeilMeander";
	rename -uid "60E39EF5-E047-FFE5-2980-F78A58C48DE4";
	setAttr -s 3 ".i1[2]"  -0.066500001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilMeander0";
	rename -uid "7B1705A5-7241-4025-5A9E-48B937576B8A";
	setAttr ".i2" 0.087780000000000011;
createNode multDL -n "MaterialVentricularVeilMeander1";
	rename -uid "B0DD1799-EB41-CF8B-0679-A5B3D57B1C21";
	setAttr ".i2" 0.04522;
createNode plusMinusAverage -n "MaterialVentricularVeilMidline";
	rename -uid "1D7D511C-B246-B6DB-B719-08938537F1EE";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilMidline0";
	rename -uid "13D4CC7F-7F4B-9844-FC63-9AB2299C31CE";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialVentricularVeilMidline1";
	rename -uid "A5346B0B-5B41-034C-8B78-F19A8803B2F9";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialVentricularVeilFromMain";
	rename -uid "F478C68F-BF4D-637B-9450-AB8AFF6CD05C";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilFromMain0";
	rename -uid "58E4F8B4-E64F-472C-6E3E-D3A7B4E29C87";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilFromMain1";
	rename -uid "F2887D70-0A49-EF2E-9616-EB8945A09579";
	setAttr ".i2" -1;
createNode clamp -n "MaterialVentricularVeilCentralLimit";
	rename -uid "B8021CC1-7E4E-ED2E-6B7F-E9BED52EF642";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilCentral";
	rename -uid "D0190ACB-AC4F-37E5-DEA5-788EFA08B385";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.46599999070167542;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5339999794960022;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot0At";
	rename -uid "30D84D60-714C-5A4A-1BF2-0291B44ED085";
	setAttr -s 2 ".i1[1]"  -0.066075802;
createNode multDL -n "MaterialVentricularVeilOffshoot0At0";
	rename -uid "AA920493-CB4D-922A-134A-CC924DC8E6C2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot0Fan";
	rename -uid "F69CF874-6D43-C7AB-D78D-53A3A9E38C45";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot0Delta";
	rename -uid "17E7C429-F444-BC93-590A-32B806A8208E";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot0Delta0";
	rename -uid "A4500782-4D4C-877C-2CD0-66953F5DD197";
	setAttr ".i2" -1.0349538469151236;
createNode multDL -n "MaterialVentricularVeilOffshoot0Delta1";
	rename -uid "75440757-AA4D-BB20-1BBB-828E32B3A368";
	setAttr ".i2" 0.63132184661822544;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot0Tangent";
	rename -uid "DC6411FE-714A-835C-D642-5C9891022FD2";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialVentricularVeilOffshoot0Tangent0";
	rename -uid "BFCFF044-6244-E5EF-98B7-0AA7B41BD252";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot0Across";
	rename -uid "0BF205EC-A54E-F7CE-9893-329C563F831A";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot0Across0";
	rename -uid "F5D3CB70-9142-F3DA-6822-00AA6644D1B0";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot0Across1";
	rename -uid "A64C408C-EE4B-B633-A36D-9593D7DE4719";
	setAttr ".i2" -1;
createNode multDL -n "MaterialVentricularVeilOffshoot0Across2";
	rename -uid "C9F33BF7-3245-90B5-9232-B69C5E6C569D";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialVentricularVeilOffshoot0TipLimit";
	rename -uid "43893C9D-8A43-C25A-A2BF-6580496E9B10";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot0Tip";
	rename -uid "26A9C541-564C-497E-FAD7-85B1F4974086";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48790851235389709;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51209145784378052;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialVentricularVeilOffshoot0EndLimit";
	rename -uid "5AEBC2BE-6244-2879-4BD1-3A858E16FCBA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot0End";
	rename -uid "A0715824-C043-2B97-5790-71A06ED00F91";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70852506160736084;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialVentricularVeilOffshoot0Reach";
	rename -uid "D8C8071F-BD46-7630-DA85-F8A1EE056B51";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot1At";
	rename -uid "D9919901-2941-AF2D-1B24-FE840FDED8DC";
	setAttr -s 2 ".i1[1]"  -0.27643746;
createNode multDL -n "MaterialVentricularVeilOffshoot1At0";
	rename -uid "29E3D3DC-8442-1EA0-7640-F9BCC88FF32C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot1Fan";
	rename -uid "01B008C7-454A-5CF9-F6FC-E4895B2D27ED";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot1Delta";
	rename -uid "C7824F52-9B46-0A5E-07C0-49A1AC7C1D5D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot1Delta0";
	rename -uid "38A5F371-8A48-AD69-2C42-BC9FEC1EBE6B";
	setAttr ".i2" 1.2592190089952955;
createNode multDL -n "MaterialVentricularVeilOffshoot1Delta1";
	rename -uid "EF7FCDED-CE4F-86BF-1677-B79F26A0EC2C";
	setAttr ".i2" -0.76812359548713027;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot1Tangent";
	rename -uid "46B0668E-9C40-8288-AD7E-66996A81DE33";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialVentricularVeilOffshoot1Tangent0";
	rename -uid "C512EE91-A845-AAF3-6480-538F176FE73F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot1Across";
	rename -uid "BBF3CFDE-7B45-B43C-F33C-908189DC05A0";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot1Across0";
	rename -uid "A0B44B8C-3946-9A0A-5EE9-90B57A31CA0F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot1Across1";
	rename -uid "B28102D4-EF42-1C95-2DD6-349DBEF2C2A2";
	setAttr ".i2" -1;
createNode multDL -n "MaterialVentricularVeilOffshoot1Across2";
	rename -uid "F10C73EF-284F-D073-58CC-3781C59F3224";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialVentricularVeilOffshoot1TipLimit";
	rename -uid "BB0CA7FE-CD47-6D2B-30A9-7CBC5BB8E116";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot1Tip";
	rename -uid "07C8D037-AC4A-CD82-9E2F-748B0757EB3F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48471903800964355;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51528096199035645;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialVentricularVeilOffshoot1EndLimit";
	rename -uid "C3F2E9CB-4143-238F-A162-78AD2BD74434";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot1End";
	rename -uid "F396405B-F849-FF07-1A26-3ABE78D0FE94";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.69656473398208618;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialVentricularVeilOffshoot1Reach";
	rename -uid "4CC49BF7-7747-D36E-4674-9881A79A1B8C";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot2At";
	rename -uid "F6C78EE8-C540-535E-2713-B2AC70D5BB65";
	setAttr -s 2 ".i1[1]"  -0.41437054;
createNode multDL -n "MaterialVentricularVeilOffshoot2At0";
	rename -uid "A443D1FF-1041-0596-1FD2-F8A077F8F53B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot2Fan";
	rename -uid "022D0BC1-4E47-2409-0C7D-608952DBCCD5";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot2Delta";
	rename -uid "3FBC087E-5A40-779B-576A-11A6CF1D98CA";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot2Delta0";
	rename -uid "137EAF53-4740-22AD-0C4D-13AB9E79AE4E";
	setAttr ".i2" -0.8323719699616946;
createNode multDL -n "MaterialVentricularVeilOffshoot2Delta1";
	rename -uid "3E816B8F-B04D-050C-A36D-EBBE7F880524";
	setAttr ".i2" 0.50774690167663372;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot2Tangent";
	rename -uid "01DF9EA2-034C-B3AC-56B2-AF94B1D5AC52";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialVentricularVeilOffshoot2Tangent0";
	rename -uid "E054E943-784D-4213-93AD-92AC6C903DD0";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot2Across";
	rename -uid "CBB69B61-AA46-43A3-783C-639BAAE63A9D";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot2Across0";
	rename -uid "89E4139F-174B-9F0D-0CE0-CBBA74FC2710";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot2Across1";
	rename -uid "65679398-D546-9607-FB9A-34AE8CD4845F";
	setAttr ".i2" -1;
createNode multDL -n "MaterialVentricularVeilOffshoot2Across2";
	rename -uid "BCB554B8-904D-630A-3520-D89CD69DF7A4";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialVentricularVeilOffshoot2TipLimit";
	rename -uid "8D0EFC0B-BB44-9185-4F44-E29208D018B6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot2Tip";
	rename -uid "501F0791-754E-7F7D-899C-FBAF2BD3F7E9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47700309753417969;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52299690246582031;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialVentricularVeilOffshoot2EndLimit";
	rename -uid "3F6C5AEB-514B-5758-833A-76B064C9FADF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot2End";
	rename -uid "7D6DC5FD-2946-1950-BDA3-0981143CDD13";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68780887126922607;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialVentricularVeilOffshoot2Reach";
	rename -uid "204DCE30-4345-F4E6-ED47-B58070AC1E3C";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot3At";
	rename -uid "B9BFF6E7-A440-3DF5-1C31-CDB96A784596";
	setAttr -s 2 ".i1[1]"  -0.61630911;
createNode multDL -n "MaterialVentricularVeilOffshoot3At0";
	rename -uid "5083B600-E844-C800-235D-F482106BF2A2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot3Fan";
	rename -uid "D971563A-3C40-8FAF-E969-D8B54AC1EDE2";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot3Delta";
	rename -uid "FA9FBC29-744C-A31C-6D0A-1EBE12A3EF11";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot3Delta0";
	rename -uid "87CFF0AE-304A-4DB7-6EE9-66B958EB209A";
	setAttr ".i2" 0.5642367120768117;
createNode multDL -n "MaterialVentricularVeilOffshoot3Delta1";
	rename -uid "4EA8BA76-D944-3460-29CB-ACA9CEDC46DF";
	setAttr ".i2" -0.34418439436685511;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot3Tangent";
	rename -uid "1DA5DD29-BC43-3862-C952-B289F8D673EE";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialVentricularVeilOffshoot3Tangent0";
	rename -uid "1EDF09E2-C346-8ED5-3EEB-C3B1B0EE3677";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot3Across";
	rename -uid "068A9A09-D14C-7BE9-77BC-D6A42A76BF82";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot3Across0";
	rename -uid "78F89094-EE4F-9F3B-BC68-3EA91B225BBD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot3Across1";
	rename -uid "53AF407E-D140-13DA-EE0A-8F96F1BB53F1";
	setAttr ".i2" -1;
createNode multDL -n "MaterialVentricularVeilOffshoot3Across2";
	rename -uid "5C3C482A-F743-4F15-2508-AA85A5688519";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialVentricularVeilOffshoot3TipLimit";
	rename -uid "5B381F25-2644-788B-864C-34A682519FBA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot3Tip";
	rename -uid "443AF3BD-EC45-F65E-D4DD-30B8AE2C0437";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4792124330997467;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52078753709793091;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialVentricularVeilOffshoot3EndLimit";
	rename -uid "163B8606-5845-4DAB-330C-C18F807FEEA5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot3End";
	rename -uid "EF9F43A7-5845-150A-43A2-AD9FD372308C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71674996614456177;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialVentricularVeilOffshoot3Reach";
	rename -uid "5E53A9D8-2547-EC55-AAEE-A6852A2AC6CD";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot4At";
	rename -uid "BC121C3B-2949-5D62-A0C3-DC8628888CBB";
	setAttr -s 2 ".i1[1]"  -0.7684595;
createNode multDL -n "MaterialVentricularVeilOffshoot4At0";
	rename -uid "11AD60F6-A947-4C78-54BD-D1B2BEA4DD06";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot4Fan";
	rename -uid "6AC4DCCE-D542-8A8B-9B90-E785A1D848A4";
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot4Delta";
	rename -uid "F3A2D23A-FF4C-1E13-0045-77821E70F5F3";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot4Delta0";
	rename -uid "F60FEAA9-9D45-7D0C-4AD6-B587B2D1DB2C";
	setAttr ".i2" -0.95866871497667594;
createNode multDL -n "MaterialVentricularVeilOffshoot4Delta1";
	rename -uid "20FFF2EC-8D43-9C89-2343-00809A8DBAA9";
	setAttr ".i2" 0.5847879161357723;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot4Tangent";
	rename -uid "10197429-694C-0821-93D7-C3B264B8221A";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialVentricularVeilOffshoot4Tangent0";
	rename -uid "82D29A5D-0040-F7ED-7589-86B14EA1F360";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialVentricularVeilOffshoot4Across";
	rename -uid "8BA1ACCC-404C-AFE1-F854-20A95165E317";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialVentricularVeilOffshoot4Across0";
	rename -uid "CDB9EA94-774D-C66D-3257-D4A03C7C0CEB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialVentricularVeilOffshoot4Across1";
	rename -uid "4347B94B-E54F-5B5A-2A5B-119DC7C2D62F";
	setAttr ".i2" -1;
createNode multDL -n "MaterialVentricularVeilOffshoot4Across2";
	rename -uid "476FC9F1-3E41-F1BE-63F3-CA9B2707641E";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialVentricularVeilOffshoot4TipLimit";
	rename -uid "90AA62CE-784B-4C30-6D13-1C887EA2D75C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot4Tip";
	rename -uid "F2E7249B-CA48-9C1F-3DBA-8886CCA4CFC7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48842224478721619;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5115777850151062;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialVentricularVeilOffshoot4EndLimit";
	rename -uid "FB9F4A84-984B-C9D8-D19F-B1A7363796BE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilOffshoot4End";
	rename -uid "0D6AC5F1-3346-1D3E-04AC-369EB3E2CC37";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67269700765609741;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialVentricularVeilOffshoot4Reach";
	rename -uid "0357B02B-3540-6B13-0C05-ED84B43F5405";
createNode max -n "MaterialVentricularVeilFork";
	rename -uid "0DF0F711-2B4F-BCBF-E1EA-1C96BEF76DD6";
	setAttr -s 5 ".i";
	setAttr -s 5 ".i";
createNode max -n "MaterialVentricularVeilTree";
	rename -uid "170FC2DF-D347-A3FB-6368-65B9BD67821C";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialVentricularVeilMembrane";
	rename -uid "CCC803A8-E146-7D71-0285-4ABC5B5879BE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialVentricularVeilMembraneMatrix";
	rename -uid "A28D1558-2046-7CD2-1264-53AB4EF340D6";
	setAttr ".re" -type "float2" 15 2 ;
	setAttr ".of" -type "float2" 0.44622803 0.8085022 ;
	setAttr ".r" 14;
createNode plusMinusAverage -n "MaterialVentricularVeilThreads";
	rename -uid "8BF46D6B-5946-C93E-6136-2CAA4BEB5526";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialVentricularVeilThreads0";
	rename -uid "5B7A5FD4-1846-002C-CB94-16990415F8F9";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialVentricularVeilThreads1";
	rename -uid "CCAFFEC3-8243-FC35-BCC5-8C83ADCD9FBD";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialVentricularVeilAdherentLimit";
	rename -uid "32414310-0041-3337-6C34-95994BF6EC3F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilAdherent";
	rename -uid "0C40DE3B-4749-C91D-D538-A39866F6BA87";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialVentricularVeilIslands";
	rename -uid "159A9044-C242-FDE7-A08F-C9A5B65E7679";
createNode plusMinusAverage -n "MaterialVentricularVeilVeil";
	rename -uid "4FCC04C4-F546-592A-DF01-CD9BCF04C0F3";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialVentricularVeilVeil0";
	rename -uid "7C23CD1A-FD46-430A-48A5-D8A931C175CC";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialVentricularVeilVeil1";
	rename -uid "40080D80-9D4D-1AA1-C489-0093756BF045";
	setAttr ".i2" -0.484;
createNode multDL -n "MaterialVentricularVeilVeil2";
	rename -uid "43735CDA-7F4D-DD72-7371-6796AB5FEEF7";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialVentricularVeilVeil3";
	rename -uid "F27F5027-6748-1550-E329-7A9367A72859";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialVentricularVeilVeil4";
	rename -uid "E7A0D981-034D-56B9-3E48-E98971FF8BAB";
	setAttr ".i2" 0.187;
createNode plusMinusAverage -n "MaterialVentricularVeilAbove";
	rename -uid "76DBAD77-0D47-04AC-0BE7-9BBCB7E5748D";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialVentricularVeilAbove0";
	rename -uid "78B36EEA-4746-7E14-CA5D-1596BCB97320";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialVentricularVeilAbove1";
	rename -uid "7D5CD32F-354F-DC07-C77F-EEB202509652";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialVentricularVeilAbove2";
	rename -uid "179DE144-D442-F687-F5FC-36B625CFF7CA";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialVentricularVeilAbove3";
	rename -uid "D982DC66-D647-4D4D-8B0E-C8B6C1212AF7";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialVentricularVeilAbove4";
	rename -uid "01C7DE22-2D4F-D5C9-2C66-F0BEA388CE38";
	setAttr ".i2" 0.16082;
createNode multDL -n "MaterialVentricularVeilAbove5";
	rename -uid "790E6D7C-6040-2950-F710-1F8D7A566382";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialVentricularVeilWetness";
	rename -uid "1C1E33EA-D54A-66CF-3A21-54A24DA795F6";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialVentricularVeilWetness0";
	rename -uid "D92F6491-CB49-F761-6511-8FAAB45661AD";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialVentricularVeilWetness1";
	rename -uid "091A4AF5-DA4C-C051-D452-D0B06FEA715A";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialVentricularVeilWetness2";
	rename -uid "1B6C6DBB-F64B-02A8-C1D1-DAA09270986D";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialVentricularVeilWetness3";
	rename -uid "21FD3AAD-6F4A-7FCE-7F0A-B5B64E3107CE";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialVentricularVeilWetness4";
	rename -uid "28FD2BAB-1144-5A2D-ECC3-71BE735B1784";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialVentricularVeilColourInputLimit";
	rename -uid "E6FBB4CD-4744-B1FB-510E-D991C59DDDF0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialVentricularVeilReliefInputLimit";
	rename -uid "0D16C508-324C-A8D1-1843-B082DD0CC9FE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialVentricularVeilFinishInputLimit";
	rename -uid "8F168258-7D4B-D2D5-229B-3490F3AEE71E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialVentricularVeilBody";
	rename -uid "FE54000B-9044-171F-801C-16A3909C09E0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.12213878 0.015208514 0.01850022 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.34191442 0.082282707 0.088655584 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.56471151 0.23074006 0.17788842 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.78353781 0.41788507 0.28744084 ;
createNode ramp -n "MaterialVentricularVeilFinish";
	rename -uid "0440A140-2846-45CE-49B5-B7AC740A7D20";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.43099999 0.43099999 0.43099999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.27900001 0.27900001 0.27900001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.127 0.127 0.127 ;
createNode ramp -n "MaterialVentricularVeilFieldSection";
	rename -uid "2AC71210-2146-6480-57CA-3FB589240EF8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialVentricularVeil";
	rename -uid "3479FA35-D741-E351-AA69-9D81BD14EA26";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0149 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 9.107 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.136 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.098 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3940000534057617;
	setAttr ".specular_anisotropy" 0.18799999356269836;
	setAttr ".transmission" 0.53100001811981201;
	setAttr ".transmission_depth" 0.0182;
	setAttr ".subsurface" 0.32100000977516174;
	setAttr ".subsurface_scale" 0.046700000000000005;
	setAttr ".coat" 0.17100000381469727;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [2.4, 1.8, 0.0149], \"componentUuid\": \"8fd4ec5e-8a2a-54aa-88f1-2499244a2f1d\", \"composition\": \"Thin outer tissue over heart muscle\", \"depthCm\": 0.0149, \"digest\": \"440eda6c8ec675d55fc4dd13d3b5c041331cb33728e94978e995d71e954245fb\", \"domain\": \"surfaceHeight\", \"evidence\": \"The outer heart wall has its own membrane. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Epicardium\", \"fineMm\": 0.098, \"finish\": \"Light overlying tissue broken by deep wine tracery\", \"heightCm\": 1.8, \"high\": 0.431, \"ior\": 1.394, \"key\": \"VentricularVeil\", \"largeMm\": 9.107, \"layerUuid\": \"4ad59d4a-3bca-5548-b821-86a4b33132e2\", \"liquid\": false, \"low\": 0.127, \"midMm\": 1.136, \"name\": \"Ventricle, superficial epicardium\", \"objectUuid\": \"f458d512-539c-5569-8606-68473bcd60d1\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Over the ventricular crossing fibres\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 14, \"aspect\": 1.761, \"axisWidth\": 0.034, \"contact\": {\"chartMm\": [24, 18], \"componentUuid\": \"74baa2d8-1770-52b0-a37a-461c16fae127\", \"frame\": \"Heart\", \"grainUuid\": \"230f1fbf-0ea2-532d-888e-894ea4fff6c1\", \"key\": \"CrossingWall\", \"layerUuid\": \"c609b30a-be66-593b-a08d-f0e9a3e22321\", \"mate\": \"outer\", \"nMm\": [-8.4, 0], \"normal\": \"+N\", \"objectUuid\": \"f458d512-539c-5569-8606-68473bcd60d1\", \"originMm\": [0, 0, 0], \"peerUuid\": null, \"scope\": \"Outer ventricular muscle\", \"seat\": \"plan\", \"uuid\": \"4a6d2b02-c91b-5d7f-9681-4caa13edcd28\", \"uvMm\": [0, 0, 24, 18], \"verified\": false}, \"count\": 5, \"fat\": 0.187, \"ratio\": 5.33, \"solidTransmission\": {\"amount\": 0.531, \"referenceMm\": 0.182}, \"strength\": 0.484, \"vertical\": false, \"warp\": 0.133}, \"seat\": \"f6efcad5-a09c-52ab-823b-c07038fe352b\", \"side\": 1, \"support\": {\"asset\": \"CrossingWall\", \"book\": \"Heart\", \"digest\": \"af1613a7f451387ea36262a1f589015853f3995e3b57c675dbc812ab5d578411\", \"kind\": \"contact\", \"uuid\": \"4a6d2b02-c91b-5d7f-9681-4caa13edcd28\"}}, \"process\": \"study_organ_veil\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.188, \"coat\": 0.171, \"subsurface\": 0.321, \"subsurfaceMm\": 0.467}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/19-1-heart-anatomy\"], \"structure\": \"Swept fine collagen with an oblique vascular fork\", \"tones\": [\"622125\", \"9e5154\", \"c68475\", \"e5ad92\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"eb9bc32b-47f6-5dc9-a649-1ffc70155278\", \"warpFraction\": 0.133, \"widthCm\": 2.4}");
createNode bump2d -n "MaterialVentricularVeilImpression";
	rename -uid "945FE4FB-7245-8FD1-FA52-EFA3209D80F5";
	setAttr ".bd" 0.014899999834597111;
createNode shadingEngine -n "MaterialVentricularVeilCasting";
	rename -uid "B1EE881D-9848-7768-C83E-BA8F3D270B1F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "0A69A077-4A4C-AB14-C5F7-97BBDBD20906";
createNode polyCube -n "polyCube3";
	rename -uid "664E10EF-FB47-BED1-34FA-0AB86A90289F";
	setAttr ".w" 2.4;
	setAttr ".h" 0.396;
	setAttr ".d" 1.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel3";
	rename -uid "FC2EDF60-C041-9FA6-163D-AD9AB5AD1503";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialVentricularVeilRead";
	rename -uid "129F7866-8C40-715A-6701-8BA83E0FCF91";
	setAttr ".i1" -type "float3" 0.6057927 0.24308023 1 ;
createNode ramp -n "MaterialCoronaryBedBreadth";
	rename -uid "717761DC-BF41-8FD3-E5CC-6EBF6BE61F2D";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCoronaryBedBreadthFrame";
	rename -uid "A2C39706-A84A-111C-71E4-31995F065FC6";
createNode ramp -n "MaterialCoronaryBedLength";
	rename -uid "3CB839AB-5941-DFF8-28FB-AE9636FE97E6";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCoronaryBedLengthFrame";
	rename -uid "2F8E9B76-0A4B-DAB7-4F85-6FBDFB4CDC89";
createNode noise -n "MaterialCoronaryBedLobularShape";
	rename -uid "5E1A75D5-F341-FE1D-8DE9-2AA62C6F117D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCoronaryBedLobularShapeMatrix";
	rename -uid "630A5AD4-6F4E-534D-4E53-B19F8869B615";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.32432556 0.80787659 ;
	setAttr ".r" -26;
createNode noise -n "MaterialCoronaryBedFlank";
	rename -uid "BDC1FC21-FE4A-525F-0217-029D936AB522";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCoronaryBedFlankMatrix";
	rename -uid "87A4C3C2-6446-76A8-4F03-42ACA08AC890";
	setAttr ".re" -type "float2" 5 3 ;
	setAttr ".of" -type "float2" 0.37661743 0.73519897 ;
	setAttr ".r" 26;
createNode noise -n "MaterialCoronaryBedIslets";
	rename -uid "B1AF3F3A-DB4A-37D0-A17F-49A9282828F2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCoronaryBedIsletsMatrix";
	rename -uid "5435A816-B84B-3DE5-84DB-DC8165DAE883";
	setAttr ".re" -type "float2" 101 63 ;
	setAttr ".of" -type "float2" 0.97669983 0.58724976 ;
createNode noise -n "MaterialCoronaryBedSurface";
	rename -uid "BCE2A53F-394F-11AB-83C6-6BA150B1D01A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 7;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCoronaryBedSurfaceMatrix";
	rename -uid "551D4D15-9048-E95D-32A0-B8A64C30EE59";
	setAttr ".re" -type "float2" 6 1 ;
	setAttr ".of" -type "float2" 0.25534058 0.11787415 ;
	setAttr ".r" -26;
createNode clamp -n "MaterialCoronaryBedSpineCurveLimit";
	rename -uid "2844A657-564E-B7CB-5712-489615EFBA61";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedSpineCurve";
	rename -uid "796E93EB-3949-B89F-9F2F-91988D6566FD";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.26994097 0.26994097 0.26994097 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.34264621 0.34264621 0.34264621 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.40322426 0.40322426 0.40322426 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.48553935 0.48553935 0.48553935 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.64554352 0.64554352 0.64554352 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.74643713 0.74643713 0.74643713 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.64661616 0.64661616 0.64661616 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.42443082 0.42443082 0.42443082 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.24987288 0.24987288 0.24987288 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.19104356 0.19104356 0.19104356 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.21087433 0.21087433 0.21087433 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.25400609 0.25400609 0.25400609 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.29650789 0.29650789 0.29650789 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.34946615 0.34946615 0.34946615 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.4447872 0.4447872 0.4447872 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.60956383 0.60956383 0.60956383 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.82282263 0.82282263 0.82282263 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.98132718 0.98132718 0.98132718 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.95474684 0.95474684 0.95474684 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.74144322 0.74144322 0.74144322 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.5062353 0.5062353 0.5062353 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.355335 0.355335 0.355335 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.22625263 0.22625263 0.22625263 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.12539226 0.12539226 0.12539226 ;
createNode plusMinusAverage -n "MaterialCoronaryBedMeander";
	rename -uid "5D034C81-4D41-6BA5-60B1-3C833D2A8A81";
	setAttr -s 3 ".i1[2]"  -0.082500003;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedMeander0";
	rename -uid "54081018-F646-3464-BD4C-52AE074BBF0D";
	setAttr ".i2" 0.10890000000000001;
createNode multDL -n "MaterialCoronaryBedMeander1";
	rename -uid "6CE5A29D-584A-9201-5845-E2940445A7C7";
	setAttr ".i2" 0.056100000000000004;
createNode plusMinusAverage -n "MaterialCoronaryBedMidline";
	rename -uid "36A6E70C-3944-9FFA-4B08-17AF2287D37E";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedMidline0";
	rename -uid "7B0B88EB-114C-9E62-6CEC-C9AB6608D387";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialCoronaryBedMidline1";
	rename -uid "4E18A9F2-574C-7C1D-363E-E4B6FD1C9854";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedFromMain";
	rename -uid "F6E7D217-4F43-9622-3875-E09DCA30A610";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedFromMain0";
	rename -uid "718B5F88-524D-9415-2E29-75BD65501652";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedFromMain1";
	rename -uid "4AEB6AEF-3947-4604-E3BA-8E825135E5E9";
	setAttr ".i2" -1;
createNode clamp -n "MaterialCoronaryBedCentralLimit";
	rename -uid "D4B2F963-F54D-4A91-B202-71A1C09F359B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedCentral";
	rename -uid "A3C3BBAA-4445-B725-BD93-93A8442A4A39";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.45300000905990601;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.54699999094009399;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot0At";
	rename -uid "1431F1AC-CB40-2493-3C66-D4BF69711774";
	setAttr -s 2 ".i1[1]"  -0.10387469;
createNode multDL -n "MaterialCoronaryBedOffshoot0At0";
	rename -uid "CF19DEAB-124A-14B8-6831-8BBB1CF95E1C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot0Fan";
	rename -uid "CD6CA753-804E-C26C-0520-17801B9834BD";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot0Delta";
	rename -uid "C98A9BAD-9E44-5E78-3EFC-55B8A69AAD1F";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot0Delta0";
	rename -uid "BAFE0DCB-334B-FD7F-EAAF-ADB502A97E07";
	setAttr ".i2" -0.83446820648369124;
createNode multDL -n "MaterialCoronaryBedOffshoot0Delta1";
	rename -uid "655414B3-624D-6C28-8753-67AABB2AAAA7";
	setAttr ".i2" 0.50902560595505164;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot0Tangent";
	rename -uid "58687378-1442-A10A-83A7-D4A9BCFCC604";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot0Tangent0";
	rename -uid "3D8B7815-BE4A-656B-08AA-0A9CCCEE90C9";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot0Across";
	rename -uid "1CD3E862-6342-C25D-5AAD-1B806DCBEC3E";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot0Across0";
	rename -uid "B7844D77-894B-66DE-2B0C-F18C7F9B70C1";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot0Across1";
	rename -uid "B0A65AFA-B941-E678-2369-D6842387B0B0";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot0Across2";
	rename -uid "10B760A2-4B4A-D1CA-575D-AE91D329B366";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot0TipLimit";
	rename -uid "0143B6EF-C242-34FC-EBD1-F98B7AE63FDF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot0Tip";
	rename -uid "E8DEC430-654F-E15E-C9E3-8E82BC84AC39";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4748033881187439;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5251966118812561;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot0EndLimit";
	rename -uid "CF8723CB-E542-23D7-82B3-E0B846F291D3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot0End";
	rename -uid "58CA4730-2D47-A557-3762-DC94192360FC";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66673487424850464;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot0Reach";
	rename -uid "1760E761-F340-9504-C705-8D90DECE8E15";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot1At";
	rename -uid "0F26E3A1-8642-83D4-38D1-6EAE4B78B2E0";
	setAttr -s 2 ".i1[1]"  -0.2093735;
createNode multDL -n "MaterialCoronaryBedOffshoot1At0";
	rename -uid "B9183F97-7448-CF5D-DF80-5FBFF4F098BB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot1Fan";
	rename -uid "A2497F47-2242-3E49-AF94-598514C64793";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot1Delta";
	rename -uid "4A9D85A5-E94A-43A4-ED43-AEAE599EC8AA";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot1Delta0";
	rename -uid "C04816FC-7142-EDC9-776C-65A9002A44AF";
	setAttr ".i2" 1.513896542083482;
createNode multDL -n "MaterialCoronaryBedOffshoot1Delta1";
	rename -uid "CED7D492-0243-2D37-B19B-0A90F99017C2";
	setAttr ".i2" -0.92347689067092398;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot1Tangent";
	rename -uid "FDA446CA-B740-04AD-E0EB-9FA7D3E0A866";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot1Tangent0";
	rename -uid "6C0DCBB1-0641-F52B-AF6B-EABE08CEC971";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot1Across";
	rename -uid "8BA53DFB-B44C-8BFE-B5B2-B19A16493560";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot1Across0";
	rename -uid "063DAF82-4341-FF1A-2294-9AB50C111F82";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot1Across1";
	rename -uid "BF2CF99D-904E-2163-1F0F-0B9B8D000910";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot1Across2";
	rename -uid "1917855E-5F40-30B9-888F-AAB7B2A010DB";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot1TipLimit";
	rename -uid "FB9B55D7-D345-251B-0007-D09475895E8A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot1Tip";
	rename -uid "50B74A75-2E45-03EF-E57A-8583EA93DA77";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4778992235660553;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52210080623626709;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot1EndLimit";
	rename -uid "A75208DE-1C44-4316-FA30-A4B5C85A60FA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot1End";
	rename -uid "D4228B53-0942-51EC-D35A-EFA16ED6D3DB";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72308516502380371;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot1Reach";
	rename -uid "EDE96643-9D4F-3F15-82E2-D389AF272AA3";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot2At";
	rename -uid "96EC8B71-F141-5061-D400-90ACC5F52D1F";
	setAttr -s 2 ".i1[1]"  -0.29678869;
createNode multDL -n "MaterialCoronaryBedOffshoot2At0";
	rename -uid "687BD66A-9B4A-0BC2-474A-89B3B15569CE";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot2Fan";
	rename -uid "30980419-4F4C-6768-A3B4-AA933F8372BA";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot2Delta";
	rename -uid "4F68613A-3D44-A3E6-49C3-4AAC4DC96AD2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot2Delta0";
	rename -uid "5709F488-C74C-3DE5-C9F5-CD91B567A590";
	setAttr ".i2" -0.92601633378090209;
createNode multDL -n "MaterialCoronaryBedOffshoot2Delta1";
	rename -uid "BC9539E2-E147-14AA-BB18-44B347EE76AA";
	setAttr ".i2" 0.56486996360635022;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot2Tangent";
	rename -uid "252F6510-DE44-2422-9672-14B4F1A1BB1A";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot2Tangent0";
	rename -uid "3CE12393-6B42-FED9-0727-73A2C124D93C";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot2Across";
	rename -uid "18FF0E90-764E-E8CB-0DA4-919ACD580A4A";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot2Across0";
	rename -uid "57DC4296-3348-A971-0F8F-22ABD9C96492";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot2Across1";
	rename -uid "7C59758B-EB44-C600-8A95-CDAE2D507AD7";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot2Across2";
	rename -uid "0B135478-8F4B-A119-E05F-5EBBFA6C5FDB";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot2TipLimit";
	rename -uid "60277043-294F-5E10-EEE8-6A8FD9AF6F57";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot2Tip";
	rename -uid "9051C1D2-F345-E111-5DFC-AFBED3473C7B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48118835687637329;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51881164312362671;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot2EndLimit";
	rename -uid "B7365D4E-3844-A417-BB7C-4DB913B51C8C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot2End";
	rename -uid "E7E881D6-654A-FA58-76A1-0EB05FD9B03C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70049476623535156;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot2Reach";
	rename -uid "9DEC3240-D34C-F51A-A4D7-16BE33A97707";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot3At";
	rename -uid "0FF37D59-0446-9596-3F9F-819CC04265CC";
	setAttr -s 2 ".i1[1]"  -0.41493246;
createNode multDL -n "MaterialCoronaryBedOffshoot3At0";
	rename -uid "0B3A6054-BF4B-3D98-00AC-7F8F8AA2EFDC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot3Fan";
	rename -uid "5E360868-E744-A6F9-166B-02AB573A10BE";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot3Delta";
	rename -uid "0B0355BA-BD43-526C-143D-218A94DB3311";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot3Delta0";
	rename -uid "C2CF7DE6-8844-4820-EFA2-3E9F729B56BB";
	setAttr ".i2" 0.59094159605680885;
createNode multDL -n "MaterialCoronaryBedOffshoot3Delta1";
	rename -uid "75358C15-A041-229E-34E4-E592FD4E154E";
	setAttr ".i2" -0.3604743735946534;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot3Tangent";
	rename -uid "3C097B12-7D48-3D61-EFB6-A988002C462C";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot3Tangent0";
	rename -uid "F3109BBB-3D42-C563-F71A-E7A472A5F3E9";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot3Across";
	rename -uid "AC07395C-A849-A995-1BAD-C48222A6D658";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot3Across0";
	rename -uid "6F404C61-1E47-76DE-B851-D096CFFB650F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot3Across1";
	rename -uid "01F4B446-7B41-8A09-73B2-79890BC73392";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot3Across2";
	rename -uid "C61408F0-B14E-5B8E-61D8-46BA846D0773";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot3TipLimit";
	rename -uid "E45B47C7-574E-1B60-51D4-5DA148929258";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot3Tip";
	rename -uid "EA87E6CD-AD4F-86FB-2397-2EB3C4F6474D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47084742784500122;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52915257215499878;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot3EndLimit";
	rename -uid "C9CDEA73-7A48-EAF8-1741-A7A24F6751D7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot3End";
	rename -uid "F932EFB7-634B-EAEC-2EC2-4EB00F99912F";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67840147018432617;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot3Reach";
	rename -uid "42731D1B-6944-1B5A-3B0A-B3A052BB3E5B";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot4At";
	rename -uid "76724656-8B47-382C-1A8A-D68B8D0C8EE3";
	setAttr -s 2 ".i1[1]"  -0.54051906;
createNode multDL -n "MaterialCoronaryBedOffshoot4At0";
	rename -uid "1DB2474F-5F4A-3529-CCB6-B69170329257";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot4Fan";
	rename -uid "8FDC107A-AE42-B02D-D1F7-DCABE936CB19";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot4Delta";
	rename -uid "2BAB67D3-8545-3454-E424-48B4F9785B73";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot4Delta0";
	rename -uid "659394BB-AF43-E014-6436-D68EF909D2FA";
	setAttr ".i2" -0.65374392586211405;
createNode multDL -n "MaterialCoronaryBedOffshoot4Delta1";
	rename -uid "D3B5793D-A444-875E-AC04-AAAD09BAA954";
	setAttr ".i2" 0.39878379477588954;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot4Tangent";
	rename -uid "BAD387A3-824D-BD63-9EE5-C0A6282DF868";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot4Tangent0";
	rename -uid "B393B99D-2B46-606A-D6FC-0C8AFC7CBCBB";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot4Across";
	rename -uid "9DB20045-EB4E-8918-F7B4-CC8A8BB0D620";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot4Across0";
	rename -uid "D30A01D3-B74A-617A-D344-668D05631622";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot4Across1";
	rename -uid "EC3F5B03-6241-D068-FE05-DBAAAA971B39";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot4Across2";
	rename -uid "29BDBB0B-DF43-4953-4D18-56A8041C31C9";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot4TipLimit";
	rename -uid "CC5D5194-E144-3019-FC9C-2C9BEBB8E506";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot4Tip";
	rename -uid "5767E5BB-5042-6B0C-6930-B4AE399187ED";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47767335176467896;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52232664823532104;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot4EndLimit";
	rename -uid "1019B3C7-FB4E-78EE-D054-2899A120DA2A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot4End";
	rename -uid "884499AA-9D45-AA99-C054-70A41F979657";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70646840333938599;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot4Reach";
	rename -uid "E10E2313-B84E-EB6F-3901-5B8AB3669B77";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot5At";
	rename -uid "4F537D63-8E46-E6AF-97E3-CB96C817C57E";
	setAttr -s 2 ".i1[1]"  -0.66782045;
createNode multDL -n "MaterialCoronaryBedOffshoot5At0";
	rename -uid "883E0884-BE41-386F-3919-35ABC149A5BE";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot5Fan";
	rename -uid "9CCC89BB-E44C-B9B4-0D96-01ADD9E24E47";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot5Delta";
	rename -uid "A14A930D-E348-A4F7-AEFE-A1AF58DCB100";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot5Delta0";
	rename -uid "42036602-FA45-F67F-2C84-33BADFD6D23E";
	setAttr ".i2" 0.97013212413508487;
createNode multDL -n "MaterialCoronaryBedOffshoot5Delta1";
	rename -uid "17CC1347-4642-B4EE-B4BD-1EB8D5C29DE4";
	setAttr ".i2" -0.59178059572240171;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot5Tangent";
	rename -uid "6B3CDC9B-9147-2448-9D60-D09BBB8542F9";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot5Tangent0";
	rename -uid "F8E10421-5C4F-4912-B0CE-E999A4A43119";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot5Across";
	rename -uid "AF73B541-7A43-9010-8641-49915BDE2976";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot5Across0";
	rename -uid "60864DD8-C54A-92C5-B193-129111487DBC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot5Across1";
	rename -uid "B8E926BE-F24F-A9AD-BFFD-C7B9AD9046A1";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot5Across2";
	rename -uid "81B4E07F-A340-B837-84B4-3B85A106DF32";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot5TipLimit";
	rename -uid "23FAB641-D244-A323-C3D2-9195A75CD367";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot5Tip";
	rename -uid "D4E3BD67-CD4E-3CBE-69B1-948AAB0CF42D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.46904027462005615;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.53095972537994385;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot5EndLimit";
	rename -uid "FC0ABA98-2A4D-ADD8-F400-FAA03A63FAD2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot5End";
	rename -uid "E6C518DB-9F49-61FB-8DAE-C1A7DDC71009";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68638771772384644;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot5Reach";
	rename -uid "407EDE64-0845-57BA-5440-E68853C1C6EC";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot6At";
	rename -uid "2289D776-3D43-38A7-3D6F-C0A4B1E1F149";
	setAttr -s 2 ".i1[1]"  -0.79120106;
createNode multDL -n "MaterialCoronaryBedOffshoot6At0";
	rename -uid "4444B615-9A4C-31D8-733F-1F8E45910CCB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot6Fan";
	rename -uid "C7F96FE9-894E-F7A3-D05F-63B5DB4C57D6";
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot6Delta";
	rename -uid "35461919-9C4D-90DD-04DF-CCA8C1E830DC";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot6Delta0";
	rename -uid "4706FDA2-EA4F-D7EB-54DE-24AA78151AD9";
	setAttr ".i2" -1.2317423107834271;
createNode multDL -n "MaterialCoronaryBedOffshoot6Delta1";
	rename -uid "2F5C8376-7F43-0813-52E0-DFB5559050B5";
	setAttr ".i2" 0.75136280957789048;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot6Tangent";
	rename -uid "CA3C14AF-F948-1D08-DD60-31A060DE1DAB";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCoronaryBedOffshoot6Tangent0";
	rename -uid "DDAEAA74-334A-112B-AF32-F2950805067F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCoronaryBedOffshoot6Across";
	rename -uid "06C6691F-D941-19E2-1F01-67BF40E0E7E8";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCoronaryBedOffshoot6Across0";
	rename -uid "C9563957-554F-2184-F0E5-F4AF081D68F1";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCoronaryBedOffshoot6Across1";
	rename -uid "0F281783-114C-B103-D7C3-0DB261AB3909";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCoronaryBedOffshoot6Across2";
	rename -uid "16200EE5-7A47-B046-522B-92929B7402AA";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCoronaryBedOffshoot6TipLimit";
	rename -uid "FDE193F6-5C48-F283-F020-E7B96AB9DA3C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot6Tip";
	rename -uid "F52BB265-C94E-03F9-32AD-B0A5EFDDC882";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48308670520782471;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51691329479217529;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCoronaryBedOffshoot6EndLimit";
	rename -uid "2C9B4A3C-1646-7098-2C42-309414C20EA8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedOffshoot6End";
	rename -uid "6C0EB366-064D-343F-A27E-0DB00812C161";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68943983316421509;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCoronaryBedOffshoot6Reach";
	rename -uid "C4A49855-E648-6A58-91EF-0E96D8747515";
createNode max -n "MaterialCoronaryBedFork";
	rename -uid "39E219E8-5D4B-F774-47AA-658B72206E57";
	setAttr -s 7 ".i";
	setAttr -s 7 ".i";
createNode max -n "MaterialCoronaryBedTree";
	rename -uid "68D59E75-FD4E-E4F0-5F3B-859CA725AD81";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialCoronaryBedMembrane";
	rename -uid "DC23F9ED-5441-30BC-023E-00A93F156E68";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCoronaryBedMembraneMatrix";
	rename -uid "2F155304-D143-03D1-CF61-3C9D59E8C33C";
	setAttr ".re" -type "float2" 7 2 ;
	setAttr ".of" -type "float2" 0.46638489 0.78179932 ;
	setAttr ".r" -26;
createNode plusMinusAverage -n "MaterialCoronaryBedThreads";
	rename -uid "95593DBF-8443-3E2B-AE6D-FC83BCC92F29";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCoronaryBedThreads0";
	rename -uid "0B997108-4941-195C-5DCA-7F9B547638A5";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialCoronaryBedThreads1";
	rename -uid "8D13DA13-0249-CBCF-080F-BFA8F7E5EA11";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialCoronaryBedAdherentLimit";
	rename -uid "FFDA21B4-1B47-5FEE-D23B-8F81B16FFA93";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedAdherent";
	rename -uid "BF514C14-A14B-C9AF-3913-13838D0176E7";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialCoronaryBedIslands";
	rename -uid "FCA9B126-1C4F-89B5-C7AF-BEB5C84F26E0";
createNode plusMinusAverage -n "MaterialCoronaryBedVeil";
	rename -uid "EDCAD5E0-414E-00E1-54CD-E499FABDBF75";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCoronaryBedVeil0";
	rename -uid "E74FA4C8-124A-FF53-D35B-38BCC60A6B33";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialCoronaryBedVeil1";
	rename -uid "EB30F99E-6D4A-9B99-73DA-2D954DC35539";
	setAttr ".i2" -0.494;
createNode multDL -n "MaterialCoronaryBedVeil2";
	rename -uid "28107C79-1D4F-1CD5-22A3-C9ADD4652C8E";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialCoronaryBedVeil3";
	rename -uid "DAABEB8E-6B4B-157F-839D-9EA6FA484147";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialCoronaryBedVeil4";
	rename -uid "18350CB9-9348-D14A-9E14-99B62708315E";
	setAttr ".i2" 0.574;
createNode plusMinusAverage -n "MaterialCoronaryBedAbove";
	rename -uid "F933C779-844C-0F57-6EF0-45A6AB4F3F76";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialCoronaryBedAbove0";
	rename -uid "530307FA-5046-DBCE-43E9-BB94B8A8AC52";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCoronaryBedAbove1";
	rename -uid "F6789C5E-834D-2602-0509-7499CC4D04C1";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialCoronaryBedAbove2";
	rename -uid "63B3B67F-F447-6A71-693E-BE90E8F32350";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialCoronaryBedAbove3";
	rename -uid "16FB8171-0445-A514-2AF1-F499AC203276";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialCoronaryBedAbove4";
	rename -uid "A2C639FC-7641-6DF5-A092-6BA07B01C8D6";
	setAttr ".i2" 0.49363999999999997;
createNode multDL -n "MaterialCoronaryBedAbove5";
	rename -uid "CABFBE2E-0049-949A-C3CB-3A9E9D77BD20";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialCoronaryBedWetness";
	rename -uid "8C6D55B4-F64C-F7BB-FEEE-A9A7AF3DDCE4";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCoronaryBedWetness0";
	rename -uid "1F46E20F-094A-E53F-6539-43B67B0F1EA3";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialCoronaryBedWetness1";
	rename -uid "4C423E84-7145-24E6-4988-8A85F41086E6";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialCoronaryBedWetness2";
	rename -uid "9183ADAB-5549-BF1F-1B5F-F7A92697B417";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialCoronaryBedWetness3";
	rename -uid "C1BC31AE-D947-385C-6AE4-6EB2520446EA";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialCoronaryBedWetness4";
	rename -uid "52899FAA-AB45-1F48-0DA2-049E33C58240";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialCoronaryBedColourInputLimit";
	rename -uid "652DF619-6743-7C6F-FB83-37B05D34A63D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCoronaryBedReliefInputLimit";
	rename -uid "C0DD8538-C44C-1373-BDF0-96842A025780";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCoronaryBedFinishInputLimit";
	rename -uid "A46AC40A-4943-96E2-B2F1-F5A635A95246";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCoronaryBedBody";
	rename -uid "C61480DB-E843-2D2D-8F73-FAB08AC694A9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.18782078 0.02121901 0.024157632 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.43965718 0.13563333 0.063010015 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.71569347 0.37626213 0.13843161 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81484658 0.58407843 0.2704978 ;
createNode ramp -n "MaterialCoronaryBedFinish";
	rename -uid "C236652B-934B-4861-41FC-61A152360966";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.47799999 0.47799999 0.47799999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.33500001 0.33500001 0.33500001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.192 0.192 0.192 ;
createNode ramp -n "MaterialCoronaryBedFieldSection";
	rename -uid "DE17655F-484A-E943-2ED9-0BBF43CB4D1C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCoronaryBed";
	rename -uid "3BAF8474-8D46-9F9D-9FED-7D84413C9859";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.1328 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 7.944 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.34 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.237 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437000036239624;
	setAttr ".specular_anisotropy" 0.12200000137090683;
	setAttr ".subsurface" 0.44299998879432678;
	setAttr ".subsurface_scale" 0.1075;
	setAttr ".coat" 0.14699999988079071;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [2.4, 1.8, 0.1328], \"componentUuid\": \"21453c1a-9186-56fb-8513-50001410dc94\", \"composition\": \"Small fat lobules along a branching vessel\", \"depthCm\": 0.1328, \"digest\": \"bd25dc72123261c1da1197be0a8bfbf80afccb70ae536a1826ada82743b11391\", \"domain\": \"surfaceHeight\", \"evidence\": \"Fat lies locally at superficial heart vessels. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Epicardial fat\", \"fineMm\": 0.237, \"finish\": \"Ochre lobules with paler curved ridges and darker septa\", \"heightCm\": 1.8, \"high\": 0.478, \"ior\": 1.437, \"key\": \"CoronaryBed\", \"largeMm\": 7.944, \"layerUuid\": \"99717936-afa6-51c3-ac1a-891a01cfbabd\", \"liquid\": false, \"low\": 0.192, \"midMm\": 2.34, \"name\": \"Fat at a coronary groove\", \"objectUuid\": \"f458d512-539c-5569-8606-68473bcd60d1\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Beside a superficial vessel at the ventricular groove\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": -26, \"aspect\": 1.286, \"axisWidth\": 0.047, \"contact\": {\"chartMm\": [24, 18], \"componentUuid\": \"74baa2d8-1770-52b0-a37a-461c16fae127\", \"frame\": \"Heart\", \"grainUuid\": \"230f1fbf-0ea2-532d-888e-894ea4fff6c1\", \"key\": \"CrossingWall\", \"layerUuid\": \"c609b30a-be66-593b-a08d-f0e9a3e22321\", \"mate\": \"outer\", \"nMm\": [-8.4, 0], \"normal\": \"+N\", \"objectUuid\": \"f458d512-539c-5569-8606-68473bcd60d1\", \"originMm\": [0, 0, 0], \"peerUuid\": null, \"scope\": \"Outer ventricular muscle\", \"seat\": \"plan\", \"uuid\": \"4a6d2b02-c91b-5d7f-9681-4caa13edcd28\", \"uvMm\": [0, 0, 24, 18], \"verified\": false}, \"count\": 7, \"fat\": 0.574, \"ratio\": 2.891, \"strength\": 0.494, \"vertical\": false, \"warp\": 0.165}, \"seat\": \"7e278afd-1a99-5a85-99c3-3b388c73a4f6\", \"side\": 1, \"support\": {\"asset\": \"CrossingWall\", \"book\": \"Heart\", \"digest\": \"af1613a7f451387ea36262a1f589015853f3995e3b57c675dbc812ab5d578411\", \"kind\": \"contact\", \"uuid\": \"4a6d2b02-c91b-5d7f-9681-4caa13edcd28\"}}, \"process\": \"study_organ_vascular\", \"runs\": 7, \"settings\": {\"anisotropy\": 0.122, \"coat\": 0.147, \"subsurface\": 0.443, \"subsurfaceMm\": 1.075}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/19-1-heart-anatomy\"], \"structure\": \"Raised islands clustered around the sloping groove\", \"tones\": [\"78282b\", \"b16747\", \"dca568\", \"e9c98e\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"e6699663-92f9-5c8e-a180-371b7fe1c80a\", \"warpFraction\": 0.165, \"widthCm\": 2.4}");
createNode bump2d -n "MaterialCoronaryBedImpression";
	rename -uid "C59AB1BD-CB41-27B9-CA72-839F1FE2352C";
	setAttr ".bd" 0.13279999792575836;
createNode shadingEngine -n "MaterialCoronaryBedCasting";
	rename -uid "80BF8AE7-BD48-2608-69E2-E7A2E4DB4D9E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "D83F436B-A34C-D673-5381-76BE22391F2A";
createNode polyCube -n "polyCube4";
	rename -uid "14882CA7-7F45-E107-992B-8DA80C4E77B5";
	setAttr ".w" 2.4;
	setAttr ".h" 0.396;
	setAttr ".d" 1.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel4";
	rename -uid "6E830758-B84A-9498-043A-EA88DE8FE70C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCoronaryBedRead";
	rename -uid "EC887D90-D04E-0EF7-F096-7CA2FFB663B4";
	setAttr ".i1" -type "float3" 0.75900841 0.30065283 1 ;
createNode ramp -n "MaterialPleuralLustreBreadth";
	rename -uid "AC0E8064-D345-A1E0-81C2-FA871FD590DC";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPleuralLustreBreadthFrame";
	rename -uid "0D830CEA-1F4C-31B6-CD5C-47A15037DC92";
createNode ramp -n "MaterialPleuralLustreLength";
	rename -uid "56245A6F-C34A-6A61-0F89-1EBBFA627FF6";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPleuralLustreLengthFrame";
	rename -uid "D380A776-3F42-04E7-5E77-BA909AFE60B4";
createNode noise -n "MaterialPleuralLustreLobularShape";
	rename -uid "B05C75C4-3848-F752-4E86-189688386BD7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPleuralLustreLobularShapeMatrix";
	rename -uid "C95E1BC3-4345-E8AA-23DE-058191E24521";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.11593628 0.53010559 ;
	setAttr ".r" 7;
createNode noise -n "MaterialPleuralLustreFlank";
	rename -uid "AF481D12-B347-7B23-1FA7-87B03B348A9F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPleuralLustreFlankMatrix";
	rename -uid "07EA62AA-C84B-987C-8651-22AAFE990CFD";
	setAttr ".re" -type "float2" 7 4 ;
	setAttr ".of" -type "float2" 0.39318848 0.42095947 ;
	setAttr ".r" -7;
createNode noise -n "MaterialPleuralLustreIslets";
	rename -uid "E3C30A14-2D43-A7D1-B6E3-4BB316A8A6AC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPleuralLustreIsletsMatrix";
	rename -uid "9E7C54D6-FB4B-33BE-4052-FE921E33591F";
	setAttr ".re" -type "float2" 196 111 ;
	setAttr ".of" -type "float2" 0.67018127 0.89030457 ;
createNode noise -n "MaterialPleuralLustreSurface";
	rename -uid "1CD25218-F640-CA9D-2CAA-21A5EEB31781";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPleuralLustreSurfaceMatrix";
	rename -uid "1F83D6DE-FF46-BA2B-5097-1184DA6A2F40";
	setAttr ".re" -type "float2" 41 6 ;
	setAttr ".of" -type "float2" 0.90419006 0.87713623 ;
	setAttr ".r" 7;
createNode clamp -n "MaterialPleuralLustreSpineCurveLimit";
	rename -uid "46172C1D-454C-E07E-09F3-F396011EE964";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreSpineCurve";
	rename -uid "B761172B-404D-F482-1E8B-54B33212D09D";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22129354 0.22129354 0.22129354 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.33025473 0.33025473 0.33025473 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.50923091 0.50923091 0.50923091 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.70015776 0.70015776 0.70015776 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.82958025 0.82958025 0.82958025 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.85902286 0.85902286 0.85902286 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.82448512 0.82448512 0.82448512 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.7698589 0.7698589 0.7698589 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.63309276 0.63309276 0.63309276 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.34859678 0.34859678 0.34859678 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.0747483 0.0747483 0.0747483 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.047009572 0.047009572 0.047009572 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.23327836 0.23327836 0.23327836 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.42482492 0.42482492 0.42482492 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.5408206 0.5408206 0.5408206 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.6330322 0.6330322 0.6330322 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.72956967 0.72956967 0.72956967 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.79687583 0.79687583 0.79687583 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.79285866 0.79285866 0.79285866 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.7047568 0.7047568 0.7047568 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.55450064 0.55450064 0.55450064 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.39376625 0.39376625 0.39376625 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.29185942 0.29185942 0.29185942 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.29991999 0.29991999 0.29991999 ;
createNode plusMinusAverage -n "MaterialPleuralLustreMeander";
	rename -uid "C0BC1D53-504E-D0C7-76E1-9793BEF2C2A2";
	setAttr -s 3 ".i1[2]"  -0.1145;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreMeander0";
	rename -uid "CFEE8B4E-8040-D18F-1E5C-12BBEDC94F15";
	setAttr ".i2" 0.15114000000000002;
createNode multDL -n "MaterialPleuralLustreMeander1";
	rename -uid "7752862E-6846-87A0-00CF-9B8E698A8125";
	setAttr ".i2" 0.077860000000000013;
createNode plusMinusAverage -n "MaterialPleuralLustreMidline";
	rename -uid "7A6071CF-A644-565C-3DF1-EDB87E9755CA";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreMidline0";
	rename -uid "B22879B6-654B-23E3-DE16-98B4C27A2A25";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialPleuralLustreMidline1";
	rename -uid "D4C7A78A-D344-232F-F89F-4EB8B30C0371";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreFromMain";
	rename -uid "CCA06C66-6C48-E803-5FF7-BD98D134471F";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreFromMain0";
	rename -uid "B51EBA19-3640-FCBC-AAD2-3B866E4AFCF2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreFromMain1";
	rename -uid "3FA18F9D-4246-25D2-AC40-78B5522CB46C";
	setAttr ".i2" -1;
createNode clamp -n "MaterialPleuralLustreCentralLimit";
	rename -uid "FFDAEA71-504F-C022-E294-BFA7904AA185";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreCentral";
	rename -uid "5E705126-2645-5907-573D-158307F62E60";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48399999737739563;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51599997282028198;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot0At";
	rename -uid "37F31E75-2E4E-50A4-FB6A-42A1DDC86B4D";
	setAttr -s 2 ".i1[1]"  -0.073676504;
createNode multDL -n "MaterialPleuralLustreOffshoot0At0";
	rename -uid "DA2BC5BB-974B-5D77-27E2-41AEA5BF6815";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot0Fan";
	rename -uid "19F66F3F-DC4E-9459-AB84-19B9A8EF711D";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot0Delta";
	rename -uid "9FDB3EA2-004F-050F-C46F-639B099CF43D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot0Delta0";
	rename -uid "52386C68-C640-26DE-2CFF-5DB61868CDA7";
	setAttr ".i2" -1.4249537266032044;
createNode multDL -n "MaterialPleuralLustreOffshoot0Delta1";
	rename -uid "584A03B0-AC40-7CC9-64AD-49A6A5A91B6E";
	setAttr ".i2" 0.86922177322795469;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot0Tangent";
	rename -uid "BE210542-B941-4124-05CE-53A7DFF7AAE6";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot0Tangent0";
	rename -uid "E435E28E-1443-4087-FEDA-2882062BA56F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot0Across";
	rename -uid "8A89B81F-2D44-65AC-0728-F994D0FBB977";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot0Across0";
	rename -uid "F8ABF0CA-5E43-16F8-6E77-9CB3DD738F5C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot0Across1";
	rename -uid "755B6C2F-9F44-A905-8F76-F1AFC6E6F4AF";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot0Across2";
	rename -uid "99E6EBA0-AC4E-2D32-3B25-DF9B0889149B";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot0TipLimit";
	rename -uid "D9CE272A-314A-E55D-C393-B4856F0BBE68";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot0Tip";
	rename -uid "2AAD28A8-8943-E5C4-763F-A7AFD2DF2822";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49102357029914856;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50897639989852905;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot0EndLimit";
	rename -uid "22CB23E4-3141-9C8A-5238-AC80EC45224E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot0End";
	rename -uid "B1B8EBCE-CF40-827A-601C-F39FAC96106F";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66325247287750244;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot0Reach";
	rename -uid "399E31D2-2046-9EAD-F918-FEB1B7F600B3";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot1At";
	rename -uid "77B79A74-1747-108F-B851-82A8D1864EF4";
	setAttr -s 2 ".i1[1]"  -0.19431517;
createNode multDL -n "MaterialPleuralLustreOffshoot1At0";
	rename -uid "06C2D061-4D46-7828-CF20-77B736D40CC6";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot1Fan";
	rename -uid "8C05148B-B043-B0F8-BC1E-7AAEB1C4A86F";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot1Delta";
	rename -uid "760DF75C-984E-82E5-E6F8-D0A3800BDB70";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot1Delta0";
	rename -uid "9A0948D0-0C43-B8F9-E6BA-C4A998AA3BC0";
	setAttr ".i2" 1.1989766199273968;
createNode multDL -n "MaterialPleuralLustreOffshoot1Delta1";
	rename -uid "138B305D-564B-6E7E-A850-0981C3843BBC";
	setAttr ".i2" -0.731375738155712;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot1Tangent";
	rename -uid "9C6F1366-4241-7C37-F616-0C92E3055ED8";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot1Tangent0";
	rename -uid "698277F5-AA4A-231E-4F10-659D6EECE07E";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot1Across";
	rename -uid "E464502B-DC4F-4481-3503-048660361F76";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot1Across0";
	rename -uid "E7937A0C-694A-6452-4122-4AAF490E6864";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot1Across1";
	rename -uid "CED4B065-8745-36FA-6416-D389968FED70";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot1Across2";
	rename -uid "86DF85E9-E94A-1E82-70A7-6A9EDC5A6E8A";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot1TipLimit";
	rename -uid "4EC6FD54-134E-9A02-3279-3EA8BB33AFD1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot1Tip";
	rename -uid "7D5D48D8-7249-BB9E-B8BF-C6913F6C44ED";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4923136830329895;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5076863169670105;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot1EndLimit";
	rename -uid "C1963FBB-654E-B018-D239-B9B7DA59836F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot1End";
	rename -uid "D3EE704C-6340-DAE5-EE33-D8B066CD5459";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67334765195846558;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot1Reach";
	rename -uid "9FCF590E-CC4D-B657-5C4D-7B9438E87F17";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot2At";
	rename -uid "3309318D-974D-D708-670C-ECB4F9B2CE9F";
	setAttr -s 2 ".i1[1]"  -0.30649859;
createNode multDL -n "MaterialPleuralLustreOffshoot2At0";
	rename -uid "C7E81649-614F-C374-5DAD-8B905A8D18C1";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot2Fan";
	rename -uid "C55DC12F-BB41-5432-320B-48A102C7B58A";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot2Delta";
	rename -uid "0E792B9F-7548-7823-8641-85A35980DE1A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot2Delta0";
	rename -uid "D3E7C32C-5C43-621D-386E-83AACB9B8CB3";
	setAttr ".i2" -0.84132811428316279;
createNode multDL -n "MaterialPleuralLustreOffshoot2Delta1";
	rename -uid "65A4817C-3048-755A-8782-1E8F2E5F4BB0";
	setAttr ".i2" 0.51321014971272927;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot2Tangent";
	rename -uid "75AFB0F3-B241-0E16-D5D1-D880F1E6A729";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot2Tangent0";
	rename -uid "D338BBF5-5D4C-ECD5-64E4-518216BFB244";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot2Across";
	rename -uid "4DC8194B-834D-15F0-5FD2-0DAE4360650D";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot2Across0";
	rename -uid "A6FAD20F-704A-D698-A811-E4B2855E6333";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot2Across1";
	rename -uid "89C697B7-F443-F0BA-E4CB-9CA2A8EE81F0";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot2Across2";
	rename -uid "C2D0C8FF-684D-7B3F-3B4F-F7B7373CE785";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot2TipLimit";
	rename -uid "664B9A78-134D-1C44-C72F-4DABF9DA6800";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot2Tip";
	rename -uid "1D3D7118-644E-F996-6ECF-16969EB7CDA1";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49383631348609924;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50616371631622314;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot2EndLimit";
	rename -uid "6A98AA75-324E-1E27-79A6-E3BF2CFDBE06";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot2End";
	rename -uid "8688DCD9-794F-4EE3-FEFF-709F18478C2A";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.69226276874542236;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot2Reach";
	rename -uid "2247F399-A045-22E6-0EF9-DD8939404F76";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot3At";
	rename -uid "48019913-D94E-E8AF-BE2F-BBA9C2A02627";
	setAttr -s 2 ".i1[1]"  -0.44066283;
createNode multDL -n "MaterialPleuralLustreOffshoot3At0";
	rename -uid "1C0205E3-404D-DC07-AD3B-CF8165A55507";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot3Fan";
	rename -uid "646BC346-AF45-A5AB-9DF2-64ABA9DB2DD7";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot3Delta";
	rename -uid "618D43A8-8844-111F-B5E5-61A077C68EAE";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot3Delta0";
	rename -uid "8E30A8ED-5546-239B-7563-FB863814E47C";
	setAttr ".i2" 1.3987252285559104;
createNode multDL -n "MaterialPleuralLustreOffshoot3Delta1";
	rename -uid "9BB031E1-D34C-1E94-C794-3B9091F13444";
	setAttr ".i2" -0.85322238941910533;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot3Tangent";
	rename -uid "F10A37AB-4A4B-E013-347B-5393D725E313";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot3Tangent0";
	rename -uid "57DA2D33-EF4B-3612-E927-B18291FFD5C5";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot3Across";
	rename -uid "54B6B907-AC4B-0B41-B9DC-EF9F808A5BB2";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot3Across0";
	rename -uid "3C1F6B21-A245-7D98-6CCA-9A9353178596";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot3Across1";
	rename -uid "673C072E-AB46-03B3-EF02-4285D685DB98";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot3Across2";
	rename -uid "8F22CBD1-F84A-5337-D9EF-78A5B0B90E01";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot3TipLimit";
	rename -uid "9CCA42D9-254D-9023-F5FC-1FA8C66D3863";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot3Tip";
	rename -uid "27291B00-EC44-FADC-AECF-C29BCAFB174E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49368283152580261;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50631719827651978;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot3EndLimit";
	rename -uid "7B9D0A3E-A041-D7D8-BF09-019007B9D919";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot3End";
	rename -uid "9E0C83A6-6F4E-04E0-D26B-59976B53B54C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71531718969345093;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot3Reach";
	rename -uid "330D9780-9947-E445-3118-B8ADADB82018";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot4At";
	rename -uid "6145531F-FD40-7873-7F6D-E6B07CDECB9E";
	setAttr -s 2 ".i1[1]"  -0.54767925;
createNode multDL -n "MaterialPleuralLustreOffshoot4At0";
	rename -uid "432CE904-6A43-8C6B-63EF-159B6B8894C7";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot4Fan";
	rename -uid "C23314B5-DC42-F611-4481-598A8E37E5A8";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot4Delta";
	rename -uid "1FB6B64F-334E-F1B8-5136-13A7EC99AA1F";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot4Delta0";
	rename -uid "A2682406-4C4D-5315-7FC2-10B51474AAD2";
	setAttr ".i2" -1.508805905835628;
createNode multDL -n "MaterialPleuralLustreOffshoot4Delta1";
	rename -uid "77B9B2ED-8D45-33BB-BA9D-D09F84E1A2D2";
	setAttr ".i2" 0.92037160255973305;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot4Tangent";
	rename -uid "7BCE746B-414E-F995-1499-8E9F71B0D4F3";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot4Tangent0";
	rename -uid "3EA2BA3C-5E4C-5099-EC71-D8A6423F6694";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot4Across";
	rename -uid "61278EB7-304A-DEA5-77DF-ACBE6DECEC31";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot4Across0";
	rename -uid "E6B268FF-254E-9183-7527-1EBB559BB4AD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot4Across1";
	rename -uid "D3DCD25A-AF4C-901D-B89F-CFAC2528CED5";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot4Across2";
	rename -uid "CDE31E57-7C48-017C-EDC5-FDB41FCBE6D4";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot4TipLimit";
	rename -uid "DE34C5D6-3F40-7837-7D10-3CBAF89B902D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot4Tip";
	rename -uid "997C35E7-814E-615D-159A-0FA6C32DF577";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49293899536132812;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50706100463867188;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot4EndLimit";
	rename -uid "00005EDC-294F-3239-C53E-9CB4CD23B9AD";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot4End";
	rename -uid "1BA79A5D-4848-A471-BB0F-D79F0D83E2F7";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.69989919662475586;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot4Reach";
	rename -uid "DC3FC784-BC43-D621-05DF-EFA04EEB0FA2";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot5At";
	rename -uid "88D23892-F448-DDE3-1C30-9E836A7624AA";
	setAttr -s 2 ".i1[1]"  -0.6480276;
createNode multDL -n "MaterialPleuralLustreOffshoot5At0";
	rename -uid "9624BC4A-BD47-6138-93D7-07B054EF1467";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot5Fan";
	rename -uid "C3FF8445-DD40-9D90-BB66-5CAB83A67A00";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot5Delta";
	rename -uid "E76D7902-B146-DC62-3214-FF9FD11811EF";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot5Delta0";
	rename -uid "77EEEDBD-164C-4AD9-A033-60979B688DAE";
	setAttr ".i2" 0.85446756026615778;
createNode multDL -n "MaterialPleuralLustreOffshoot5Delta1";
	rename -uid "F7A27481-4A49-B91B-7B34-AD9AEB08A270";
	setAttr ".i2" -0.52122521176235626;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot5Tangent";
	rename -uid "857E19A1-3942-A197-3962-96AE3A9E47DD";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot5Tangent0";
	rename -uid "F1F235C5-C74F-8336-9A25-33A73D3C7A72";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot5Across";
	rename -uid "434B5BF5-7D42-7C7D-E85C-76A6677A15DE";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot5Across0";
	rename -uid "B90F26B5-6840-9764-E023-D98AE46BF6C7";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot5Across1";
	rename -uid "FEBF5A8E-AF45-1311-33B1-A0941429204E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot5Across2";
	rename -uid "E47595B9-8B40-C04B-34B5-9AB2E38143C0";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot5TipLimit";
	rename -uid "1D6838CF-A146-2C4B-BFA9-B2BCF27DB00B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot5Tip";
	rename -uid "2C5FA64A-EC4D-A215-C30E-54988784D71D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49332433938980103;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50667566061019897;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot5EndLimit";
	rename -uid "E847B22A-FE47-BBD2-7A27-46B5A0BB56ED";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot5End";
	rename -uid "801D177D-794E-AED1-EF8C-7E92E5761F8C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.69442659616470337;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot5Reach";
	rename -uid "C3BE7C27-2144-E234-3F60-BB8DA475354B";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot6At";
	rename -uid "6E931B5F-554F-BACB-6B10-7CB7F6BEF128";
	setAttr -s 2 ".i1[1]"  -0.76574802;
createNode multDL -n "MaterialPleuralLustreOffshoot6At0";
	rename -uid "9C007192-4C4B-7B0B-B6FE-BCA7BDADABAF";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot6Fan";
	rename -uid "7BA183F1-6A4E-0A9B-510C-FB8EEA591CB1";
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot6Delta";
	rename -uid "797185CD-0B43-E2A6-3860-F687A7E0FC7B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot6Delta0";
	rename -uid "E98F0D93-DD4C-E176-A65C-98A340BA5EDD";
	setAttr ".i2" -1.0872532084852549;
createNode multDL -n "MaterialPleuralLustreOffshoot6Delta1";
	rename -uid "BF99C040-FF40-CF86-CBD4-148897AD2101";
	setAttr ".i2" 0.66322445717600542;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot6Tangent";
	rename -uid "7E5082EA-0443-E01F-E247-E0B1C5079AF7";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPleuralLustreOffshoot6Tangent0";
	rename -uid "89E3CDA4-204D-0760-45AA-29B221B23C70";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPleuralLustreOffshoot6Across";
	rename -uid "D0725615-D747-DD3E-D4CC-759601E3B355";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPleuralLustreOffshoot6Across0";
	rename -uid "84F5BDCF-534C-A8F0-A159-508268A23E21";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPleuralLustreOffshoot6Across1";
	rename -uid "B21352A3-BD4E-6E29-C25D-D7AB1A3CADF6";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPleuralLustreOffshoot6Across2";
	rename -uid "9009B240-DD41-6B2C-E6F7-B298C78591FE";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPleuralLustreOffshoot6TipLimit";
	rename -uid "1D7D58B7-064E-4D83-00EF-0F9A6463DBD5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot6Tip";
	rename -uid "AD84CD33-5044-57A4-E154-BFA27548EE3E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49194306135177612;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50805693864822388;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPleuralLustreOffshoot6EndLimit";
	rename -uid "F97650AF-CD41-94A9-C67C-499561DD1950";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreOffshoot6End";
	rename -uid "6F15B0BA-5649-3C2A-C226-2392A36EA57D";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72221112251281738;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPleuralLustreOffshoot6Reach";
	rename -uid "B05D4D15-E04E-7F17-E29D-0B862D9D10ED";
createNode max -n "MaterialPleuralLustreFork";
	rename -uid "1F3D28FF-F946-B8B1-60DF-468D369142CC";
	setAttr -s 7 ".i";
	setAttr -s 7 ".i";
createNode max -n "MaterialPleuralLustreTree";
	rename -uid "4FE39586-7140-696B-45C5-4B80A11868CC";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialPleuralLustreMembrane";
	rename -uid "690B40E5-1F4D-2B1D-AE34-9090F1A16416";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 4;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPleuralLustreMembraneMatrix";
	rename -uid "43535497-6243-3170-15F9-5D8A4809C506";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".of" -type "float2" 0.38928223 0.42895508 ;
	setAttr ".r" 7;
createNode plusMinusAverage -n "MaterialPleuralLustreThreads";
	rename -uid "5DB5F76B-2840-CE78-10BB-95887D76CAB1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPleuralLustreThreads0";
	rename -uid "19EABBF5-7A4B-2498-0A6A-C28168FB794D";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialPleuralLustreThreads1";
	rename -uid "79365A30-6648-BCEA-419A-6A89979F447B";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialPleuralLustreAdherentLimit";
	rename -uid "D4C8B9DA-6448-87C6-E463-0BBE09582745";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreAdherent";
	rename -uid "C011561A-404E-6604-CF16-A39F04DE7282";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialPleuralLustreIslands";
	rename -uid "E58239EA-4843-8B3C-838B-B1B69E83DACA";
createNode plusMinusAverage -n "MaterialPleuralLustreVeil";
	rename -uid "3C35F5C8-E84E-7522-D41D-4FB5E34C07FF";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialPleuralLustreVeil0";
	rename -uid "E1A29F2E-7D40-329B-986D-3DB80D9B3DEC";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialPleuralLustreVeil1";
	rename -uid "27946FE1-7C4E-1051-9368-ECB4898692EC";
	setAttr ".i2" -0.29;
createNode multDL -n "MaterialPleuralLustreVeil2";
	rename -uid "D4F79E84-9E49-E718-9D0D-618E4B7850AE";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialPleuralLustreVeil3";
	rename -uid "07F5823B-7346-DC10-F27D-E5A1963A02C2";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialPleuralLustreVeil4";
	rename -uid "4C67B87C-A144-7252-62AC-AF9D276F47C2";
	setAttr ".i2" 0.047;
createNode plusMinusAverage -n "MaterialPleuralLustreAbove";
	rename -uid "25692DB7-0648-4054-7DA4-6A9A1206D5AE";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialPleuralLustreAbove0";
	rename -uid "CD385426-E64A-F00D-ACA6-55A154088F06";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialPleuralLustreAbove1";
	rename -uid "6AD9D244-CC4E-6FA8-897F-AB899905F8F5";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialPleuralLustreAbove2";
	rename -uid "63F42F8A-C243-0233-2291-B9BDA84F9E5B";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialPleuralLustreAbove3";
	rename -uid "62DBEAB2-4541-4583-25B3-ACB6A49D624C";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialPleuralLustreAbove4";
	rename -uid "8140523D-6D40-693D-82AF-C69FDFB91850";
	setAttr ".i2" 0.04042;
createNode multDL -n "MaterialPleuralLustreAbove5";
	rename -uid "78D425B4-994F-8EA1-8E98-7580C78DD899";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialPleuralLustreWetness";
	rename -uid "C8B58E28-DF4A-2920-BCA5-E2A5A6884765";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialPleuralLustreWetness0";
	rename -uid "0BB253E0-B341-425B-2CDE-EF9A047396C0";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialPleuralLustreWetness1";
	rename -uid "EC0CCD2D-1C48-B738-E055-CF98415AFD07";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialPleuralLustreWetness2";
	rename -uid "0D3261AC-5244-F5AF-EDD9-C48AA0A37874";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialPleuralLustreWetness3";
	rename -uid "53291E38-3343-7AB7-0072-51A171720FA3";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialPleuralLustreWetness4";
	rename -uid "D232867A-D14E-8193-51EF-B5B0CEDAB096";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialPleuralLustreColourInputLimit";
	rename -uid "9C04D224-1548-5E36-5FDC-C2BD467B24BB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialPleuralLustreReliefInputLimit";
	rename -uid "30A0D3A5-B24A-CA57-6D0B-D7BD351C00D5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialPleuralLustreFinishInputLimit";
	rename -uid "22A1BEB5-5C4B-EF16-F6B7-E2B3D664C266";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPleuralLustreBody";
	rename -uid "2850DAB3-674F-0B6F-BF5D-C59A32D98572";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.074213572 0.02121901 0.031896032 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.23839757 0.084376208 0.090841711 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.46207699 0.25415209 0.22696587 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.66538727 0.46207699 0.3662526 ;
createNode ramp -n "MaterialPleuralLustreFinish";
	rename -uid "DA284AB1-6B41-C26F-DBE9-00B4CF5D86EA";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.39700001 0.39700001 0.39700001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.27950001 0.27950001 0.27950001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.162 0.162 0.162 ;
createNode ramp -n "MaterialPleuralLustreFieldSection";
	rename -uid "32BF6B1F-214A-7104-6C8F-199912DDAE69";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialPleuralLustre";
	rename -uid "8619E9C5-C745-8EC0-6C5D-16A82F8C52B0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0093 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 10.352 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.964 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.143 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.378000020980835;
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".transmission" 0.54500001668930054;
	setAttr ".transmission_depth" 0.0147;
	setAttr ".subsurface" 0.29800000786781311;
	setAttr ".subsurface_scale" 0.0238;
	setAttr ".coat" 0.12999999523162842;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [2.8, 1.9, 0.0093], \"componentUuid\": \"8d51bc84-7923-5898-85da-d5c2487df1a8\", \"composition\": \"Thin pleural membrane and underlying markings\", \"depthCm\": 0.0093, \"digest\": \"ce1f26bf98fc8084b6f1c3ca665533c46af1b3605af1993e442461a7a2c7347b\", \"domain\": \"surfaceHeight\", \"evidence\": \"Visceral and parietal membranes face one another across a gap. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Pleura\", \"fineMm\": 0.143, \"finish\": \"Smoke pink with slate tracery, strong smooth coat\", \"heightCm\": 1.9, \"high\": 0.397, \"ior\": 1.378, \"key\": \"PleuralLustre\", \"largeMm\": 10.352, \"layerUuid\": \"335b760c-9cc8-53cb-9f3b-8114eaa24384\", \"liquid\": false, \"low\": 0.162, \"midMm\": 1.964, \"name\": \"Visceral pleura on the costal surface\", \"objectUuid\": \"8d2087ef-7d15-5bf4-9280-3fa5620c0159\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Taut over an expanded upper lobe\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 7, \"aspect\": 1.17, \"axisWidth\": 0.016, \"count\": 7, \"fat\": 0.047, \"ratio\": 3.59, \"solidTransmission\": {\"amount\": 0.545, \"referenceMm\": 0.147}, \"strength\": 0.29, \"vertical\": true, \"warp\": 0.229}, \"seat\": \"13a519ae-4dad-5252-ad9d-b3c98ff7a3f9\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_veil\", \"runs\": 7, \"settings\": {\"anisotropy\": 0.14, \"coat\": 0.13, \"subsurface\": 0.298, \"subsurfaceMm\": 0.238}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/22-2-the-lungs\"], \"structure\": \"Thin tapering superficial branches over lobular tissue\", \"tones\": [\"4d2832\", \"865255\", \"b58a83\", \"d5b5a3\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"3b4d14e2-cab6-5cfb-a92e-dba4545ebd5d\", \"warpFraction\": 0.229, \"widthCm\": 2.8}");
createNode bump2d -n "MaterialPleuralLustreImpression";
	rename -uid "12CE5E89-C149-7C6C-FD61-4B83A617A4CB";
	setAttr ".bd" 0.0093000000342726707;
createNode shadingEngine -n "MaterialPleuralLustreCasting";
	rename -uid "F6C71407-8D40-35C3-DFA7-7EBE396B5F22";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "0A0D6E5D-A04A-F801-F068-30A010BCAB3C";
createNode polyCube -n "polyCube5";
	rename -uid "0DF2606D-D347-DBD0-96DF-B9B33F42C84E";
	setAttr ".w" 2.8;
	setAttr ".h" 0.418;
	setAttr ".d" 1.9;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel5";
	rename -uid "6A3A0A3E-8B45-BD68-4D22-76B3B7E186F8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialPleuralLustreRead";
	rename -uid "06D7184B-D14D-57AA-1ACA-C0A550A207CA";
	setAttr ".i1" -type "float3" 0.46618024 0.22419699 1 ;
createNode ramp -n "MaterialCostalFaceBreadth";
	rename -uid "9ADD5217-CA4D-F7CA-7410-45BD4CA6597D";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCostalFaceBreadthFrame";
	rename -uid "1F8A0033-1C47-647B-E2EA-179F08E1A941";
createNode ramp -n "MaterialCostalFaceLength";
	rename -uid "418DAE47-DC47-3080-438F-1DAE262FAC90";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCostalFaceLengthFrame";
	rename -uid "757E6260-AD43-E389-78F2-CD808A926900";
createNode noise -n "MaterialCostalFaceLobularShape";
	rename -uid "37DDB33A-3640-BE96-C027-36A41C63755B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCostalFaceLobularShapeMatrix";
	rename -uid "94507517-C747-0A96-0FC9-09B28AE66F76";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.53727722 0.13816833 ;
	setAttr ".r" 63;
createNode noise -n "MaterialCostalFaceFlank";
	rename -uid "31C0EBFC-984D-33D7-B2F5-27A098FF434E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCostalFaceFlankMatrix";
	rename -uid "D2CE56D1-0D41-887B-01CE-01BB4ABE4223";
	setAttr ".re" -type "float2" 17 9 ;
	setAttr ".of" -type "float2" 0.8792572 0.042144775 ;
	setAttr ".r" -63;
createNode noise -n "MaterialCostalFaceIslets";
	rename -uid "72ADC77D-0941-E1BF-3685-FF99F0AF8ACD";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCostalFaceIsletsMatrix";
	rename -uid "84934EB0-D744-3D86-DF63-DAB4DD82745A";
	setAttr ".re" -type "float2" 199 105 ;
	setAttr ".of" -type "float2" 0.043106079 0.72003174 ;
createNode noise -n "MaterialCostalFaceSurface";
	rename -uid "E49F26C6-2F4F-FC34-1B53-68BE5C6C8A96";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCostalFaceSurfaceMatrix";
	rename -uid "1D7EDB14-F74F-3453-003F-E3894DC67E83";
	setAttr ".re" -type "float2" 83 11 ;
	setAttr ".of" -type "float2" 0.26438904 0.11723328 ;
	setAttr ".r" 63;
createNode clamp -n "MaterialCostalFaceSpineCurveLimit";
	rename -uid "DDBC9DAE-0845-5B34-892B-4CBE64182AE5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceSpineCurve";
	rename -uid "192C4E00-6148-313A-7C3F-F1887222728C";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.40840486 0.40840486 0.40840486 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.33996147 0.33996147 0.33996147 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.33671874 0.33671874 0.33671874 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.36824632 0.36824632 0.36824632 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.39911285 0.39911285 0.39911285 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.42700574 0.42700574 0.42700574 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.5048852 0.5048852 0.5048852 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.66697371 0.66697371 0.66697371 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.79890996 0.79890996 0.79890996 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.71431607 0.71431607 0.71431607 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.44584823 0.44584823 0.44584823 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.23515727 0.23515727 0.23515727 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.17773251 0.17773251 0.17773251 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.17651178 0.17651178 0.17651178 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.19992128 0.19992128 0.19992128 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.31181452 0.31181452 0.31181452 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.52025396 0.52025396 0.52025396 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.74807513 0.74807513 0.74807513 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.91075438 0.91075438 0.91075438 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.96831471 0.96831471 0.96831471 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.92593598 0.92593598 0.92593598 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.81789088 0.81789088 0.81789088 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.69123912 0.69123912 0.69123912 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.58047533 0.58047533 0.58047533 ;
createNode plusMinusAverage -n "MaterialCostalFaceMeander";
	rename -uid "3FE4A83A-754C-A8A2-F552-A793018EB432";
	setAttr -s 3 ".i1[2]"  -0.0535;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceMeander0";
	rename -uid "AAC755A4-054E-84FB-13CA-7BB1492CDCF9";
	setAttr ".i2" 0.07062;
createNode multDL -n "MaterialCostalFaceMeander1";
	rename -uid "EA37D150-CB4A-8CC3-E200-E6B6CDCA9709";
	setAttr ".i2" 0.03638;
createNode plusMinusAverage -n "MaterialCostalFaceMidline";
	rename -uid "E4287F46-4445-3189-5EE6-3087E6D42FA3";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceMidline0";
	rename -uid "9D607CBF-A04F-D37C-1AEE-098C51979B49";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialCostalFaceMidline1";
	rename -uid "7BD49DAF-174F-DC79-1E59-C6835CBDE345";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCostalFaceFromMain";
	rename -uid "729926BC-7A49-0972-D46F-23A4B58EC0C5";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceFromMain0";
	rename -uid "C046FBD0-F14F-0E9E-CDB3-F7BBF304E91A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceFromMain1";
	rename -uid "DC2C357B-9745-16CA-87DA-64A01A6AAAC3";
	setAttr ".i2" -1;
createNode clamp -n "MaterialCostalFaceCentralLimit";
	rename -uid "06B61067-A842-1359-CD2B-3495103A1EC4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceCentral";
	rename -uid "FB6000F9-7B41-5805-A344-318CA28E286F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48399999737739563;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51599997282028198;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot0At";
	rename -uid "A8206673-2D43-2934-716D-5680CFD7A5AA";
	setAttr -s 2 ".i1[1]"  -0.077599667;
createNode multDL -n "MaterialCostalFaceOffshoot0At0";
	rename -uid "591AFB9C-1545-5804-BB49-85B604483F39";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot0Fan";
	rename -uid "FFBE0F80-1348-8605-DBD9-BCB554C7F27D";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot0Delta";
	rename -uid "03B820F0-2446-1CF1-2A58-EBB4AFE49344";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot0Delta0";
	rename -uid "662EC343-C944-D6A0-24E0-AE91F3B5AD81";
	setAttr ".i2" -1.5899748011251229;
createNode multDL -n "MaterialCostalFaceOffshoot0Delta1";
	rename -uid "1B0BDEFA-DE4B-87B8-B693-0FBE3ADD1AF7";
	setAttr ".i2" 0.96988462868632497;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot0Tangent";
	rename -uid "077D4FA2-3044-D127-0341-9BBB653335E7";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCostalFaceOffshoot0Tangent0";
	rename -uid "ECF23756-8148-5FF6-7467-29985A4C4A9A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot0Across";
	rename -uid "8821022D-7A4D-F937-B8B4-41909C568A7A";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot0Across0";
	rename -uid "99365F90-EF47-8E54-FBFD-D9B5B98A766C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot0Across1";
	rename -uid "C27D3A3A-0440-D871-EA19-94BE66788983";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCostalFaceOffshoot0Across2";
	rename -uid "343926DC-5744-8AD6-24C4-D1890357A3EC";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCostalFaceOffshoot0TipLimit";
	rename -uid "88F925ED-AE46-4B19-27CC-CA8EE8F44821";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot0Tip";
	rename -uid "1622D454-BB48-CCE1-049C-EDBFA5454002";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49195650219917297;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50804352760314941;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCostalFaceOffshoot0EndLimit";
	rename -uid "31493B1B-4F46-4CF5-BB80-4FAA4049D777";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot0End";
	rename -uid "38E0BEA0-FF45-2EA1-1DA4-8FB5C162DB31";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66717559099197388;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCostalFaceOffshoot0Reach";
	rename -uid "9A23D88F-504C-DC41-2FF9-31870FBA0B7A";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot1At";
	rename -uid "75462336-994D-19AE-E24F-A68A3F64F3F9";
	setAttr -s 2 ".i1[1]"  -0.25073698;
createNode multDL -n "MaterialCostalFaceOffshoot1At0";
	rename -uid "52B6020E-DF43-1A4F-5A39-82A1972D1563";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot1Fan";
	rename -uid "E2DFE59C-3646-876E-5CD8-179F6E3862BA";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot1Delta";
	rename -uid "A361FBAD-2F4C-925F-FDCB-7CAB53EAD0C6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot1Delta0";
	rename -uid "3571C7D9-1D40-1E3C-BE54-F28B3D33AC6F";
	setAttr ".i2" 1.4721238950187989;
createNode multDL -n "MaterialCostalFaceOffshoot1Delta1";
	rename -uid "4B0801FE-4547-BB66-8DA0-B9A27DAB46F8";
	setAttr ".i2" -0.89799557596146728;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot1Tangent";
	rename -uid "AC5F68ED-384F-04AC-F312-B6A08D6E1AB1";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCostalFaceOffshoot1Tangent0";
	rename -uid "A8FD46A0-144F-3596-123F-0389B710AA30";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot1Across";
	rename -uid "3BB83D4C-0645-8D49-F6D0-2481454E79F9";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot1Across0";
	rename -uid "EEB0E6C0-0D49-8C66-DCC1-40BE98A3BEBC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot1Across1";
	rename -uid "54455715-B245-0403-5459-569AE2208298";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCostalFaceOffshoot1Across2";
	rename -uid "5A342D6A-AD44-C7D8-1813-C09CC18BA133";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCostalFaceOffshoot1TipLimit";
	rename -uid "F7BCF8A8-0448-2A75-29E6-1695C0A627D3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot1Tip";
	rename -uid "F11D7A60-A242-824F-2FC2-1488C3CE5489";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48945334553718567;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51054668426513672;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCostalFaceOffshoot1EndLimit";
	rename -uid "2FF6CCC3-024C-E5AA-6ED3-FBA648B401A0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot1End";
	rename -uid "2DB96AF6-B74A-A650-2684-9EA500005A1B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67040187120437622;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCostalFaceOffshoot1Reach";
	rename -uid "FCF95988-D747-11FE-E420-548B87A0E591";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot2At";
	rename -uid "D0EA1121-1245-463E-15F4-E7B7652F00CE";
	setAttr -s 2 ".i1[1]"  -0.41845992;
createNode multDL -n "MaterialCostalFaceOffshoot2At0";
	rename -uid "DFCAD27E-A543-C9FA-5C13-6BB89C769C53";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot2Fan";
	rename -uid "8F2B9EF5-4145-DC28-5472-86B87A3EF591";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot2Delta";
	rename -uid "0EFE8487-454C-F25C-EDE2-1E9E2499A159";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot2Delta0";
	rename -uid "0463FAD5-A34A-0172-2105-8C8300C06D78";
	setAttr ".i2" -0.73999813970298822;
createNode multDL -n "MaterialCostalFaceOffshoot2Delta1";
	rename -uid "0F69B3E8-9B45-13F0-5B1F-EC852FDA1C93";
	setAttr ".i2" 0.45139886521882283;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot2Tangent";
	rename -uid "DECED652-BB41-7690-6934-06A3447E8C6D";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCostalFaceOffshoot2Tangent0";
	rename -uid "5B41E12C-3D42-62ED-EA4C-5FB702E52A4D";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot2Across";
	rename -uid "FBA25214-D44F-626C-1584-B1B82F582CE2";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot2Across0";
	rename -uid "E2C44490-4B44-ABB8-043C-AF83EDFFB98D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot2Across1";
	rename -uid "97782F34-B142-F8C5-0F27-10AADFBFB4C7";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCostalFaceOffshoot2Across2";
	rename -uid "343B4AA7-1D4E-ECB0-1C53-3FAB15868AFC";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCostalFaceOffshoot2TipLimit";
	rename -uid "93515924-8A40-42B2-7319-3F8FD4CF23CC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot2Tip";
	rename -uid "2E2C0009-1641-A8C9-41D4-6989601723A3";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49175724387168884;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50824272632598877;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCostalFaceOffshoot2EndLimit";
	rename -uid "68957B48-D34A-0FBE-C2A9-81B1CB2C08F8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot2End";
	rename -uid "90997382-B34C-ED11-5C87-AA9A2329F172";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71936845779418945;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCostalFaceOffshoot2Reach";
	rename -uid "C9FEDE4B-8A43-D627-7522-45A942B95961";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot3At";
	rename -uid "DABCFDEB-A743-45DD-4176-78AC1F441703";
	setAttr -s 2 ".i1[1]"  -0.60055149;
createNode multDL -n "MaterialCostalFaceOffshoot3At0";
	rename -uid "2100F6CD-6A4F-0A63-F5F3-418E02776094";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot3Fan";
	rename -uid "B3AA58EC-1745-02FC-0FDA-1CBB58F02727";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot3Delta";
	rename -uid "A23C8048-5047-8B51-DB38-C3B453459DDF";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot3Delta0";
	rename -uid "4CD063E4-264F-1959-B353-E49F818210AD";
	setAttr ".i2" 0.72484970496904966;
createNode multDL -n "MaterialCostalFaceOffshoot3Delta1";
	rename -uid "FDC59477-FC42-8509-8EBA-688F0F96C991";
	setAttr ".i2" -0.44215832003112027;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot3Tangent";
	rename -uid "F94860AA-A341-4AF1-1668-3CB3D273FB4E";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCostalFaceOffshoot3Tangent0";
	rename -uid "C485F0AA-5A4B-8298-9C9B-22B3008CEA8C";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot3Across";
	rename -uid "5857BF1D-E74C-D3EA-92AF-E589380870FD";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot3Across0";
	rename -uid "0FF11549-F54B-EB76-90B4-7A98D3CCFF2F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot3Across1";
	rename -uid "4A22460E-554B-9711-A2BE-94B2A7E4A1C2";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCostalFaceOffshoot3Across2";
	rename -uid "58A25A66-904A-E469-E653-60A5971A12E9";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCostalFaceOffshoot3TipLimit";
	rename -uid "7BD0B490-784B-6B49-64F5-5F8C58DA93FC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot3Tip";
	rename -uid "B91C81BE-774B-5EFE-3C05-D899DCA5D67C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48965179920196533;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51034820079803467;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCostalFaceOffshoot3EndLimit";
	rename -uid "29FA0CDE-5B4B-EAB0-92AB-AEB8E44F2A0A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot3End";
	rename -uid "64168135-A64B-ECF5-2F33-EC9FC816DF47";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.7025449275970459;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCostalFaceOffshoot3Reach";
	rename -uid "E223D422-CC42-F45D-13A4-6C906FBF4BD3";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot4At";
	rename -uid "13436900-B646-06C2-D3A9-FBABE4ACD999";
	setAttr -s 2 ".i1[1]"  -0.77189958;
createNode multDL -n "MaterialCostalFaceOffshoot4At0";
	rename -uid "DE681033-2A40-73D5-573C-A19D703C1299";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot4Fan";
	rename -uid "7098426B-FA42-C749-ACE3-D98E22746D9D";
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot4Delta";
	rename -uid "22A97808-9549-4146-97D1-77A8D9A02E6A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot4Delta0";
	rename -uid "11B7DFDA-1F4B-651E-3242-0781527E5564";
	setAttr ".i2" -1.2673506503821335;
createNode multDL -n "MaterialCostalFaceOffshoot4Delta1";
	rename -uid "E7F55AEB-A94D-C801-588C-2CB241C5330A";
	setAttr ".i2" 0.77308389673310141;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot4Tangent";
	rename -uid "457857F2-D146-EF45-8525-188A75B1D3C3";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCostalFaceOffshoot4Tangent0";
	rename -uid "155A03C9-034B-B50C-3A5C-1A97B6BF6513";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCostalFaceOffshoot4Across";
	rename -uid "FCB07881-204B-5D11-34C0-BEB052486317";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCostalFaceOffshoot4Across0";
	rename -uid "716390A1-CD41-FA91-357D-469093079483";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCostalFaceOffshoot4Across1";
	rename -uid "A8C1E736-5944-70F3-746E-F9A0EE62771D";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCostalFaceOffshoot4Across2";
	rename -uid "766E3752-5442-2180-04E2-769A99E313DF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCostalFaceOffshoot4TipLimit";
	rename -uid "08A56D93-7A4F-A623-EB75-80B8E1FF59D7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot4Tip";
	rename -uid "9F47CCB5-DC4A-459C-8717-70A55DB743C1";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4943845272064209;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5056154727935791;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCostalFaceOffshoot4EndLimit";
	rename -uid "4956369B-704E-994C-419A-F492EE3B5198";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceOffshoot4End";
	rename -uid "60D6C8ED-D645-5A8E-28EE-98A6D82438A9";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70394831895828247;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCostalFaceOffshoot4Reach";
	rename -uid "991FAB58-8D42-3907-C3BC-D7968A0F1446";
createNode max -n "MaterialCostalFaceFork";
	rename -uid "E37970E1-014B-190D-75EA-489CC16DE2DF";
	setAttr -s 5 ".i";
	setAttr -s 5 ".i";
createNode max -n "MaterialCostalFaceTree";
	rename -uid "47D6D6FD-024D-0307-FCE8-8A8242D554D1";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialCostalFaceMembrane";
	rename -uid "7D474925-0D49-D478-486F-E291903FEBA8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCostalFaceMembraneMatrix";
	rename -uid "9851EFB2-6145-9ECC-3463-CF8768ABEEEB";
	setAttr ".re" -type "float2" 12 1 ;
	setAttr ".of" -type "float2" 0.60908508 0.010223389 ;
	setAttr ".r" 63;
createNode plusMinusAverage -n "MaterialCostalFaceThreads";
	rename -uid "BF598351-A648-C30C-70FE-EBA2C459ACA7";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCostalFaceThreads0";
	rename -uid "71217773-2F40-C167-4AAD-06B26FAC125B";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialCostalFaceThreads1";
	rename -uid "0795C024-B840-3CC4-F59C-B38C461CC982";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialCostalFaceAdherentLimit";
	rename -uid "FA99F985-4649-8766-AA33-62914FCEEF91";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceAdherent";
	rename -uid "68894E54-CC44-9CF7-21A6-FCA0527DF221";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialCostalFaceIslands";
	rename -uid "4D596303-DB42-767A-A73A-4DA7A4C55B92";
createNode plusMinusAverage -n "MaterialCostalFaceVeil";
	rename -uid "5C47FF0F-AE4E-6A24-7F17-ACB6379ECAFF";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCostalFaceVeil0";
	rename -uid "B759D873-0146-D80D-19E9-C7AAABE84A92";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialCostalFaceVeil1";
	rename -uid "DA326378-F049-B846-F221-1E87476620C0";
	setAttr ".i2" -0.269;
createNode multDL -n "MaterialCostalFaceVeil2";
	rename -uid "A97579B9-7C4B-0A97-C42E-50AEA0A938FB";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialCostalFaceVeil3";
	rename -uid "392688C7-FB45-DDF7-F674-E69DDE5FD0AC";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialCostalFaceVeil4";
	rename -uid "967FD306-E445-32DC-D4E1-0B813067EFF9";
	setAttr ".i2" 0.048;
createNode plusMinusAverage -n "MaterialCostalFaceAbove";
	rename -uid "45D7B6EA-F743-64DC-3E29-E4947B2CB49F";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialCostalFaceAbove0";
	rename -uid "5A0B8F2A-784F-FFE4-E8A7-59B78E76FDAE";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCostalFaceAbove1";
	rename -uid "95B6B18D-224E-0CD3-BCF8-C79AF5DF4EE4";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialCostalFaceAbove2";
	rename -uid "5C5887A3-2E42-C8EE-A614-5F8666F03007";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialCostalFaceAbove3";
	rename -uid "FBC69503-2E4F-6268-345C-A99B543B50F8";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialCostalFaceAbove4";
	rename -uid "BEA279EC-BF4B-9AF1-6FF6-278F17EE835B";
	setAttr ".i2" 0.04128;
createNode multDL -n "MaterialCostalFaceAbove5";
	rename -uid "A7465EC8-9B4E-13B4-4E71-4E842DA32E6E";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialCostalFaceWetness";
	rename -uid "3ACA1FF9-774B-F460-A7A2-C986C6587A11";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCostalFaceWetness0";
	rename -uid "492BC851-C248-596A-2CAA-2182EB968DED";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialCostalFaceWetness1";
	rename -uid "824F1D79-2F4D-E793-8929-6CA85E95B63F";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialCostalFaceWetness2";
	rename -uid "FD13FC2E-6546-EC18-F822-46BC5855E502";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialCostalFaceWetness3";
	rename -uid "449C717A-2F42-92A7-8C27-A98DA44C7502";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialCostalFaceWetness4";
	rename -uid "7B84E90E-4645-17D0-F380-EEA23BD3D526";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialCostalFaceColourInputLimit";
	rename -uid "DB1F2DDE-1E4B-9333-1B9A-A6AAB0E71636";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCostalFaceReliefInputLimit";
	rename -uid "344043B4-C345-AA44-296A-39B9389B7340";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCostalFaceFinishInputLimit";
	rename -uid "0450E8C3-6542-B7C2-0848-7680973EECB2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCostalFaceBody";
	rename -uid "42FC3262-EF4D-55BA-0C60-35BACCF11583";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.1682694 0.070360094 0.072271854 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.38642943 0.17144111 0.16202937 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.64447969 0.38132602 0.32314321 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.8307699 0.52099556 0.40197778 ;
createNode ramp -n "MaterialCostalFaceFinish";
	rename -uid "68928CC4-0447-529C-8922-26BE43260EFB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.39700001 0.39700001 0.39700001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.27950001 0.27950001 0.27950001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.162 0.162 0.162 ;
createNode ramp -n "MaterialCostalFaceFieldSection";
	rename -uid "566B138B-9C47-75E2-472F-3B9009628531";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCostalFace";
	rename -uid "0780C963-B543-5259-E53C-56999A47153F";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0128 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 12.31 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.963 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.166 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.378000020980835;
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".transmission" 0.36100000143051147;
	setAttr ".transmission_depth" 0.0216;
	setAttr ".subsurface" 0.29800000786781311;
	setAttr ".subsurface_scale" 0.0238;
	setAttr ".coat" 0.12999999523162842;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [3.3, 2.1, 0.0128], \"componentUuid\": \"04e8fc95-1865-5d38-9bdd-58cb66c610aa\", \"composition\": \"Fibrous outer half of the pleural pair\", \"depthCm\": 0.0128, \"digest\": \"6daf0b7b7354252aac439843aedc0a80bbde5da45f642dbc4994972022466761\", \"domain\": \"surfaceHeight\", \"evidence\": \"The adjoining body wall is separate from the lung. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Pleura\", \"fineMm\": 0.166, \"finish\": \"Cool pearl and muted brick on the sheltered face\", \"heightCm\": 2.1, \"high\": 0.397, \"ior\": 1.378, \"key\": \"CostalFace\", \"largeMm\": 12.31, \"layerUuid\": \"d5b40fd8-0b70-57da-8c46-2089de7194ee\", \"liquid\": false, \"low\": 0.162, \"midMm\": 1.963, \"name\": \"Parietal pleura, inner chest wall\", \"objectUuid\": \"7e3965ce-4590-514a-8ec3-bba6e77a661f\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"At the inner face of the thoracic cage\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 63, \"aspect\": 1.916, \"axisWidth\": 0.016, \"count\": 5, \"fat\": 0.048, \"ratio\": 6.81, \"solidTransmission\": {\"amount\": 0.361, \"referenceMm\": 0.216}, \"strength\": 0.269, \"vertical\": false, \"warp\": 0.107}, \"seat\": \"d2ddd142-205c-54ab-85f7-ea8c6c3ebeba\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_veil\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.14, \"coat\": 0.13, \"subsurface\": 0.298, \"subsurfaceMm\": 0.238}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/22-2-the-lungs\"], \"structure\": \"Long pale striations over a shallow branching field\", \"tones\": [\"724b4c\", \"a77370\", \"d2a69a\", \"ebbfaa\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"e21d75b8-ee76-52fe-986c-90e83aa773c9\", \"warpFraction\": 0.107, \"widthCm\": 3.3}");
createNode bump2d -n "MaterialCostalFaceImpression";
	rename -uid "2FAE1C13-C849-01A5-354F-37B4508C836D";
	setAttr ".bd" 0.012799999676644802;
createNode shadingEngine -n "MaterialCostalFaceCasting";
	rename -uid "E49A4AF6-B941-D9C3-8B21-69B7B7155388";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "2BC0D758-3D41-7905-8169-06A3BFA36783";
createNode polyCube -n "polyCube6";
	rename -uid "1F12D610-9841-55A8-F1FE-F386DF248852";
	setAttr ".w" 3.3;
	setAttr ".h" 0.462;
	setAttr ".d" 2.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel6";
	rename -uid "74B13E7A-AC47-FB8F-80D3-F495D24BE0AC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCostalFaceRead";
	rename -uid "ABAF1FB2-9E4F-7D9F-9F6F-5BB5AE59C6FA";
	setAttr ".i1" -type "float3" 0.34645426 0.26605356 1 ;
createNode ramp -n "MaterialAlveolarCutBreadth";
	rename -uid "C2A3BDFE-F64F-4611-84A0-C29EC8629F07";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialAlveolarCutBreadthFrame";
	rename -uid "BB4FDF95-3640-6464-38C7-3DB19F82594E";
createNode ramp -n "MaterialAlveolarCutLength";
	rename -uid "E43AA276-B34B-53B9-351D-5DA7B545969A";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialAlveolarCutLengthFrame";
	rename -uid "152FA609-4D4E-DA89-D7A6-FBA927322AE3";
createNode noise -n "MaterialAlveolarCutLobularShape";
	rename -uid "B35F2F05-5046-0FDE-F642-158047832010";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialAlveolarCutLobularShapeMatrix";
	rename -uid "07C3D3DB-9D44-973C-5BF5-4589F7CB9D77";
	setAttr ".of" -type "float2" 0.84809875 0.09828186 ;
	setAttr ".r" -24.000000000000004;
createNode noise -n "MaterialAlveolarCutFlank";
	rename -uid "449AD8CE-F144-A90C-BB5B-9ABAF4ED4C70";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialAlveolarCutFlankMatrix";
	rename -uid "FD1030F4-814C-6DD7-2E45-3B8641D93A6D";
	setAttr ".re" -type "float2" 9 5 ;
	setAttr ".of" -type "float2" 0.22174072 0.24131775 ;
	setAttr ".r" 24.000000000000004;
createNode noise -n "MaterialAlveolarCutIslets";
	rename -uid "FCB68CBC-CC4A-3BBF-1FC5-929728125B1F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialAlveolarCutIsletsMatrix";
	rename -uid "315AA99B-274C-B1CE-2B1F-77B7C089D5DD";
	setAttr ".re" -type "float2" 64 41 ;
	setAttr ".of" -type "float2" 0.52243042 0.65516663 ;
createNode noise -n "MaterialAlveolarCutSurface";
	rename -uid "DEFE2529-0747-CAE0-4704-C3A33CE58127";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialAlveolarCutSurfaceMatrix";
	rename -uid "678A9DD3-A145-82ED-367B-0AB176F5661D";
	setAttr ".re" -type "float2" 27 4 ;
	setAttr ".of" -type "float2" 0.53146362 0.29335022 ;
	setAttr ".r" -24.000000000000004;
createNode clamp -n "MaterialAlveolarCutSpineCurveLimit";
	rename -uid "7F4D9C68-ED49-3BF6-1868-2EBDEB7DB218";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutSpineCurve";
	rename -uid "EFD0B8C8-D343-A1A6-50CF-BCAB87D9125D";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55616009 0.55616009 0.55616009 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.44888267 0.44888267 0.44888267 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.36514986 0.36514986 0.36514986 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.28105691 0.28105691 0.28105691 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.1769655 0.1769655 0.1769655 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.074922457 0.074922457 0.074922457 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.063655719 0.063655719 0.063655719 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.23832624 0.23832624 0.23832624 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.55128044 0.55128044 0.55128044 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.79274642 0.79274642 0.79274642 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.84301764 0.84301764 0.84301764 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.80439001 0.80439001 0.80439001 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.74727702 0.74727702 0.74727702 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.59686959 0.59686959 0.59686959 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.36620295 0.36620295 0.36620295 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.2091278 0.2091278 0.2091278 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.21798329 0.21798329 0.21798329 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.34247637 0.34247637 0.34247637 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.48301029 0.48301029 0.48301029 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.57803702 0.57803702 0.57803702 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.6181826 0.6181826 0.6181826 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.62536234 0.62536234 0.62536234 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.6287818 0.6287818 0.6287818 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.63857955 0.63857955 0.63857955 ;
createNode plusMinusAverage -n "MaterialAlveolarCutMeander";
	rename -uid "A5804D77-C94C-47DD-3836-34917C079FA2";
	setAttr -s 3 ".i1[2]"  -0.059500001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutMeander0";
	rename -uid "28413444-624D-2524-1F6A-5081077CC120";
	setAttr ".i2" 0.07854;
createNode multDL -n "MaterialAlveolarCutMeander1";
	rename -uid "B4C6EDFF-144A-67C1-BAAD-BD9041C5EFBC";
	setAttr ".i2" 0.04046;
createNode plusMinusAverage -n "MaterialAlveolarCutMidline";
	rename -uid "A35ED181-5E4F-68D1-2866-63AA1216A548";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutMidline0";
	rename -uid "8A80A0D5-B345-04A7-6E2F-319AD4E839B8";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialAlveolarCutMidline1";
	rename -uid "95BB97B2-AB42-B8F9-1649-09AF69EA48A7";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialAlveolarCutFromMain";
	rename -uid "D062DBBA-F341-3363-6FE6-D6A85A478322";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutFromMain0";
	rename -uid "6D5E0B72-FA45-4658-A607-5C9BA6C8B340";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutFromMain1";
	rename -uid "5C521696-5D4D-2D34-DB28-F18F27A5F67A";
	setAttr ".i2" -1;
createNode clamp -n "MaterialAlveolarCutCentralLimit";
	rename -uid "E0EFDD73-7548-2907-D65C-48A7793D4C6E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutCentral";
	rename -uid "832EF983-9C4F-55DA-4383-9DA802FD6D1E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47099998593330383;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52899998426437378;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot0At";
	rename -uid "B59E2A89-7C4A-41CD-29A7-1BBEF14697B7";
	setAttr -s 2 ".i1[1]"  -0.0799018;
createNode multDL -n "MaterialAlveolarCutOffshoot0At0";
	rename -uid "570C0726-9A4B-F6B1-9C54-4E9AB934D8F3";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot0Fan";
	rename -uid "C18A8A52-AD44-7258-7CD6-79A91BB5A210";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot0Delta";
	rename -uid "4D90E2A5-924A-7C59-CF16-4CA54EFEAE6C";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot0Delta0";
	rename -uid "B96D1E86-FB4C-95F0-A8CE-A69A3E4CC9AC";
	setAttr ".i2" -0.85189629938769706;
createNode multDL -n "MaterialAlveolarCutOffshoot0Delta1";
	rename -uid "8DE5328C-304C-697F-780E-A88D8A6B1D7A";
	setAttr ".i2" 0.51965674262649519;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot0Tangent";
	rename -uid "C9D03642-5D44-B8B5-6939-CDA821ED1A32";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialAlveolarCutOffshoot0Tangent0";
	rename -uid "24F47300-6B48-3B90-FFF0-41B91FF467AF";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot0Across";
	rename -uid "F46AB9DA-0347-BE5B-7764-6D92E53BD32E";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot0Across0";
	rename -uid "3A82707F-D341-75FD-77A8-6E96D91FC4E9";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot0Across1";
	rename -uid "35C0DB99-6B4D-55CC-916F-8B89788BFA9C";
	setAttr ".i2" -1;
createNode multDL -n "MaterialAlveolarCutOffshoot0Across2";
	rename -uid "28262FCA-FC41-A0BF-A558-3B8137E5E6F2";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialAlveolarCutOffshoot0TipLimit";
	rename -uid "FAF5F89A-E04B-4D81-68FD-B3809B1B36E3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot0Tip";
	rename -uid "D85BB6C4-184D-3616-2D9A-229BC2319C6D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48946467041969299;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51053535938262939;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialAlveolarCutOffshoot0EndLimit";
	rename -uid "D77D7C88-9C46-4918-3412-A79775638383";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot0End";
	rename -uid "E15415F6-3F4F-DDAE-1189-65A9A318C085";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68637347221374512;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialAlveolarCutOffshoot0Reach";
	rename -uid "EDC165ED-664B-1AD0-1B13-84A6B41C3654";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot1At";
	rename -uid "D3128C9F-E245-F39E-67D7-40AE8F927FE0";
	setAttr -s 2 ".i1[1]"  -0.25920555;
createNode multDL -n "MaterialAlveolarCutOffshoot1At0";
	rename -uid "ABBAD0DF-3244-E6BD-B3DB-6786737502B5";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot1Fan";
	rename -uid "B8DE68F8-B64F-B13E-B92F-73BAEC9AAD58";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot1Delta";
	rename -uid "730B2D29-3941-7EE4-E94C-7A9F6B2CB20D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot1Delta0";
	rename -uid "DB358539-B848-E7BA-1167-979D516DBC3A";
	setAttr ".i2" 1.5181233414443644;
createNode multDL -n "MaterialAlveolarCutOffshoot1Delta1";
	rename -uid "5EFFF720-5040-9BAC-1232-1CBE771385B3";
	setAttr ".i2" -0.92605523828106229;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot1Tangent";
	rename -uid "F318DBAA-5B4B-DBAC-77C5-AC8D7E3133C4";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialAlveolarCutOffshoot1Tangent0";
	rename -uid "C4D20C6B-7A4C-D6B5-ACB3-C1ABD29BD2D1";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot1Across";
	rename -uid "7BA1DEEE-DD44-DEF4-5A84-51B554339085";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot1Across0";
	rename -uid "02AA6B83-6A46-F5A9-CFB0-8B9639D49FFE";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot1Across1";
	rename -uid "8BE80254-464C-B276-4131-238BF728F7D3";
	setAttr ".i2" -1;
createNode multDL -n "MaterialAlveolarCutOffshoot1Across2";
	rename -uid "074E65D5-174E-1EAC-26AC-358747351E92";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialAlveolarCutOffshoot1TipLimit";
	rename -uid "84F11545-4F40-107D-8F16-3D8105919BAE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot1Tip";
	rename -uid "58ADCF5B-4247-012D-692F-6B82F5AF5CCF";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48288342356681824;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51711660623550415;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialAlveolarCutOffshoot1EndLimit";
	rename -uid "C310D662-9F44-5C66-3364-81BF39B6239F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot1End";
	rename -uid "19C240B0-1943-790D-6668-A68CA6440FFA";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71825999021530151;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialAlveolarCutOffshoot1Reach";
	rename -uid "9FF720A3-5C41-5D52-4620-528F9D5CDA04";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot2At";
	rename -uid "1B274927-EF4A-6CE8-7BC1-3E938818094C";
	setAttr -s 2 ".i1[1]"  -0.43929172;
createNode multDL -n "MaterialAlveolarCutOffshoot2At0";
	rename -uid "9B9C87D3-984E-A5E5-CB62-0E9195D6DC13";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot2Fan";
	rename -uid "2456D0EB-5B4D-8B24-99F4-84A111958CA1";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot2Delta";
	rename -uid "CE588637-4E4C-CCAD-5257-5CA6A902D967";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot2Delta0";
	rename -uid "975ABEAF-BB47-06E8-16E0-56A41F1C09D8";
	setAttr ".i2" -1.5419266092724402;
createNode multDL -n "MaterialAlveolarCutOffshoot2Delta1";
	rename -uid "768DAC1C-8740-4552-C573-0DB04F96008F";
	setAttr ".i2" 0.9405752316561885;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot2Tangent";
	rename -uid "2EF72BEA-7947-0DC7-127D-B0BAD68B8C6D";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialAlveolarCutOffshoot2Tangent0";
	rename -uid "524A3C24-E144-A098-96CC-89AD6F518DB0";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot2Across";
	rename -uid "9A6377BF-CA4B-5A88-9783-A5BB9A65AB58";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot2Across0";
	rename -uid "AF4309F5-1443-F2E7-46E5-888E5A80C788";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot2Across1";
	rename -uid "DEA15CF9-074E-16D8-7D48-D38C4C91B375";
	setAttr ".i2" -1;
createNode multDL -n "MaterialAlveolarCutOffshoot2Across2";
	rename -uid "7B549114-5F44-37FB-7605-F58CA951A215";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialAlveolarCutOffshoot2TipLimit";
	rename -uid "2425D3F1-014A-1FBF-8840-D0AE2C72DE09";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot2Tip";
	rename -uid "5CAA7CEA-F84D-0F44-C4CC-BC8FAD39D060";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48276591300964355;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51723408699035645;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialAlveolarCutOffshoot2EndLimit";
	rename -uid "80A9CD27-C74A-5FD1-6BE2-99A0819356FF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot2End";
	rename -uid "5B1A8DFE-6744-F7E8-3E9F-3F8A191DEAF2";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70074355602264404;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialAlveolarCutOffshoot2Reach";
	rename -uid "4C1C421F-2F40-5762-7726-AE83B1EECC15";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot3At";
	rename -uid "01AF7B1F-1143-F161-81DA-51ABC2334379";
	setAttr -s 2 ".i1[1]"  -0.60773242;
createNode multDL -n "MaterialAlveolarCutOffshoot3At0";
	rename -uid "87C0A8C0-5340-CC89-FD7A-6584C14AC49D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot3Fan";
	rename -uid "01FE4C1F-6445-12BC-12E2-CEAEB38A6665";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot3Delta";
	rename -uid "2D351FE8-514A-0F10-C8CA-258136C44FB5";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot3Delta0";
	rename -uid "94F7793C-B947-5FFA-94F4-2E9A39CB2D86";
	setAttr ".i2" 0.98013064792983329;
createNode multDL -n "MaterialAlveolarCutOffshoot3Delta1";
	rename -uid "C0A6194B-A343-12FB-156B-9691463E4414";
	setAttr ".i2" -0.59787969523719831;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot3Tangent";
	rename -uid "08AB1200-8B4C-2D71-2473-9B847D975B86";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialAlveolarCutOffshoot3Tangent0";
	rename -uid "8DDF782C-C044-3B3B-0B6C-9A895F9B4D00";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot3Across";
	rename -uid "7004104D-A94C-0366-B648-E9A9243D8514";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot3Across0";
	rename -uid "D67B721D-CE47-565B-423F-74A438853412";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot3Across1";
	rename -uid "EB78D791-8340-1814-0236-8096F581EA40";
	setAttr ".i2" -1;
createNode multDL -n "MaterialAlveolarCutOffshoot3Across2";
	rename -uid "B5D6CED8-1249-9832-EE17-0C9C08911EFD";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialAlveolarCutOffshoot3TipLimit";
	rename -uid "6CBDF520-3341-E780-67F5-76822639FA34";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot3Tip";
	rename -uid "C34821B9-864D-D755-E80B-C59CDB9CCCED";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48326337337493896;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51673662662506104;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialAlveolarCutOffshoot3EndLimit";
	rename -uid "27FE9DFB-E341-91E6-4033-7180598D57FC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot3End";
	rename -uid "CF9DA9DE-9B4C-42E9-E5B4-9195AD762C2B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.6675490140914917;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialAlveolarCutOffshoot3Reach";
	rename -uid "1DE1CFA0-024C-6D12-0F81-D7AA324CE516";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot4At";
	rename -uid "228AB76E-FA40-0774-CACA-C89958F7836D";
	setAttr -s 2 ".i1[1]"  -0.79221994;
createNode multDL -n "MaterialAlveolarCutOffshoot4At0";
	rename -uid "BF59491B-6048-ACAE-87F8-9BBB5CBB276C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot4Fan";
	rename -uid "0E7C9237-5A49-C28E-2DAC-739299DEBC7F";
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot4Delta";
	rename -uid "2002DFEA-C543-41DB-4C7B-968F3AF4D066";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot4Delta0";
	rename -uid "0A7B3E26-DA4F-A66F-7AF9-CBA84475441D";
	setAttr ".i2" -1.5619514520398372;
createNode multDL -n "MaterialAlveolarCutOffshoot4Delta1";
	rename -uid "64447759-AB47-E372-C7AB-9783E78A3129";
	setAttr ".i2" 0.95279038574430064;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot4Tangent";
	rename -uid "05542D7C-B84C-A4AD-C86B-45B9202EECCA";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialAlveolarCutOffshoot4Tangent0";
	rename -uid "1DDEC786-524A-0ED4-15B6-399A6E290FA2";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialAlveolarCutOffshoot4Across";
	rename -uid "3CFDF318-B74B-4316-D255-7694BFA7A298";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutOffshoot4Across0";
	rename -uid "25E0078B-414B-9B38-1722-ACB0BDFBCF6D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialAlveolarCutOffshoot4Across1";
	rename -uid "F6B1E17E-384C-59E9-4623-899578991139";
	setAttr ".i2" -1;
createNode multDL -n "MaterialAlveolarCutOffshoot4Across2";
	rename -uid "709C1728-DC49-E13E-C4F7-099090F6CA5B";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialAlveolarCutOffshoot4TipLimit";
	rename -uid "73134DA7-514F-FACC-07F1-D7AD7C1B3FEC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot4Tip";
	rename -uid "C9972B0B-D441-9CB8-0D9C-EEB3A854951C";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48421826958656311;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5157817006111145;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialAlveolarCutOffshoot4EndLimit";
	rename -uid "F5946F31-B94C-F36D-1B07-ACA3DC2C82C8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutOffshoot4End";
	rename -uid "6B435B25-D84C-72B0-0B36-65B2317BDED6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71959543228149414;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialAlveolarCutOffshoot4Reach";
	rename -uid "A8BAAF85-144D-CE9B-EE2C-7B9E161B0AC6";
createNode max -n "MaterialAlveolarCutFork";
	rename -uid "CD053CE7-0A41-2446-679E-21928A99653A";
	setAttr -s 5 ".i";
	setAttr -s 5 ".i";
createNode max -n "MaterialAlveolarCutTree";
	rename -uid "E90F26A2-BE4E-771F-3FE8-088F1C4295F8";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialAlveolarCutMembrane";
	rename -uid "F694260F-544C-0EA9-F8EA-C3A5F93B3E2B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialAlveolarCutMembraneMatrix";
	rename -uid "991CD80F-EE48-A485-4D6E-DAAF48B8A435";
	setAttr ".re" -type "float2" 13 6 ;
	setAttr ".of" -type "float2" 0.071655273 0.63711548 ;
	setAttr ".r" -24.000000000000004;
createNode plusMinusAverage -n "MaterialAlveolarCutThreads";
	rename -uid "ACFE557A-8046-3882-285F-A6BBD5C33081";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialAlveolarCutThreads0";
	rename -uid "71709C66-9A4F-9CE8-58E5-94AA04BB06DD";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialAlveolarCutThreads1";
	rename -uid "39DDCA4B-FC46-8673-D98D-8F9C11E4B338";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialAlveolarCutAdherentLimit";
	rename -uid "AEF99001-FA47-1357-8F65-69B041CE3017";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutAdherent";
	rename -uid "39130E5B-6F4C-C0C1-558A-6CBC91518FF1";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialAlveolarCutIslands";
	rename -uid "EC9A2A66-674C-14FF-7A5B-9B91B982F8DB";
createNode clamp -n "MaterialAlveolarCutAirPocketsLimit";
	rename -uid "C2968224-2A4D-26E4-A3F2-54AA870CB8F1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutAirPockets";
	rename -uid "D0CF4D1D-A748-2CDD-F066-33B0331E7F8E";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.152 0.152 0.152 ;
	setAttr ".cel[1].ep" 0.17000000178813934;
	setAttr ".cel[1].ec" -type "float3" 0.28099999 0.28099999 0.28099999 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.36399999 0.36399999 0.36399999 ;
	setAttr ".cel[3].ep" 0.55000001192092896;
	setAttr ".cel[3].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[4].ep" 0.68000000715255737;
	setAttr ".cel[4].ec" -type "float3" 0.294 0.294 0.294 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.096000001 0.096000001 0.096000001 ;
createNode plusMinusAverage -n "MaterialAlveolarCutOpen";
	rename -uid "B2EAA92E-E440-C96F-22F0-34B33F7BA986";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutOpen0";
	rename -uid "A1F577E1-5D4B-B768-6723-F9BB3982A9C9";
	setAttr ".i2" 0.43;
createNode multDL -n "MaterialAlveolarCutOpen1";
	rename -uid "2529A744-4641-5041-7992-BD8F162ABE04";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialAlveolarCutOpen2";
	rename -uid "E6EDFB7D-9447-DC1C-75D3-1AA2557EB226";
	setAttr ".i2" 0.23;
createNode plusMinusAverage -n "MaterialAlveolarCutBags";
	rename -uid "BB010CD4-9247-605D-941D-78B691D08EA9";
	setAttr -s 4 ".i1[3]"  0.147;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialAlveolarCutBags0";
	rename -uid "90327C33-9C48-6667-5EC7-EDAE2F5B2B3A";
	setAttr ".i2" 0.724;
createNode multDL -n "MaterialAlveolarCutBags1";
	rename -uid "A64E3F7C-F342-83BF-14EC-CEA4F15534D9";
	setAttr ".i2" 0.229;
createNode multDL -n "MaterialAlveolarCutBags2";
	rename -uid "07CB4DC6-C94F-ECA8-929C-DA9A571BA23D";
	setAttr ".i2" 0.184;
createNode plusMinusAverage -n "MaterialAlveolarCutShadows";
	rename -uid "14091CD0-0643-32BD-6E7E-78927BC0406C";
	setAttr -s 5 ".i1[4]"  0.11;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialAlveolarCutShadows0";
	rename -uid "AE8B23F0-704B-2D24-459E-1E92EC81B4A2";
	setAttr ".i2" 0.314;
createNode multDL -n "MaterialAlveolarCutShadows1";
	rename -uid "D291B4A6-524D-271C-ED98-2DB3764190BF";
	setAttr ".i2" 0.555;
createNode multDL -n "MaterialAlveolarCutShadows2";
	rename -uid "8CFF33D1-3C4B-FB56-BF91-CC9548E72EF9";
	setAttr ".i2" -0.487;
createNode multDL -n "MaterialAlveolarCutShadows3";
	rename -uid "E38D7529-7042-FF81-44EE-47B0663EC079";
	setAttr ".i2" 0.197;
createNode plusMinusAverage -n "MaterialAlveolarCutWetness";
	rename -uid "9F86D8EC-F648-B180-C320-CC8AC7FD2174";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialAlveolarCutWetness0";
	rename -uid "E3DF3735-224D-E064-CF72-04B623E0B5A6";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialAlveolarCutWetness1";
	rename -uid "A74DB8BE-1045-1E4E-70C7-0EA18F065372";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialAlveolarCutWetness2";
	rename -uid "BDD4FB21-3440-61DA-4698-A393399A5402";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialAlveolarCutWetness3";
	rename -uid "098EF067-3544-BA89-2CDC-0C8486A6AC00";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialAlveolarCutWetness4";
	rename -uid "0F8FABB3-544B-F64F-FF3E-45956F00CF49";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialAlveolarCutColourInputLimit";
	rename -uid "886A2F14-3646-078B-A1AF-CDBB8602226B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialAlveolarCutReliefInputLimit";
	rename -uid "C6F50D20-E149-2ADD-0D5F-35858A41536B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialAlveolarCutFinishInputLimit";
	rename -uid "495D1D67-7449-F2B1-3F23-DC8BACF1B9FA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialAlveolarCutBody";
	rename -uid "83379D99-3940-2C73-8A8C-FFBAC17A93AD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.059511237 0.0080231931 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.18447499 0.034339808 0.039546236 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.38132602 0.090841711 0.093058966 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.64447969 0.28744084 0.24620132 ;
createNode ramp -n "MaterialAlveolarCutFinish";
	rename -uid "5B114DC7-6440-6747-A427-D2BA0AC53106";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.61299998 0.61299998 0.61299998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.43650001 0.43650001 0.43650001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
createNode ramp -n "MaterialAlveolarCutFieldSection";
	rename -uid "19FD74CF-2244-9D61-6CB0-EE8DF74A79AE";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialAlveolarCut";
	rename -uid "D3080638-4740-FDC4-4DEE-2AAF3D4C758F";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 0.96 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 0.74 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.057399999999999993 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 4.061 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.079 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.149 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3980000019073486;
	setAttr ".specular_anisotropy" 0.079999998211860657;
	setAttr ".subsurface" 0.39599999785423279;
	setAttr ".subsurface_scale" 0.0711;
	setAttr ".coat" 0.071999996900558472;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [0.96, 0.74, 0.05739999999999999], \"componentUuid\": \"94b2f44d-ce45-554e-a5d1-f91fced7d336\", \"composition\": \"Porous cut surface with visible changes in scale\", \"depthCm\": 0.05739999999999999, \"digest\": \"a5831a99ac4011306ed3dc77277e6088c9e78b017b2909066f26eab46eeceb43\", \"domain\": \"surfaceHeight\", \"evidence\": \"Subdivided tissue and small air spaces are finer than the lobular pattern. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Lung parenchyma\", \"fineMm\": 0.149, \"finish\": \"Warm brick interrupts cool grey lobules\", \"heightCm\": 0.74, \"high\": 0.613, \"ior\": 1.398, \"key\": \"AlveolarCut\", \"largeMm\": 4.061, \"layerUuid\": \"475e567f-5703-5855-8ee8-dc3de5fc390c\", \"liquid\": false, \"low\": 0.26, \"midMm\": 1.079, \"name\": \"Lung, fine lobular cut\", \"objectUuid\": \"eb595f5e-cb5f-5c1f-bd0c-48ed281b3850\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Cross section inside a lower lobe\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": -24, \"aspect\": 1.127, \"axisWidth\": 0.029, \"count\": 5, \"fat\": 0.061, \"ratio\": 1.71, \"strength\": 0.314, \"vertical\": false, \"warp\": 0.119}, \"seat\": \"1b5bc0c9-4cd9-5542-a5c1-3cfd1f834b68\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_lobes\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.08, \"coat\": 0.072, \"subsurface\": 0.396, \"subsurfaceMm\": 0.711}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/22-2-the-lungs\", \"https://openstax.org/books/anatomy-and-physiology/pages/22-1-organs-and-structures-of-the-respiratory-system\"], \"structure\": \"Crumbly fine pores under branching boundaries\", \"tones\": [\"451618\", \"773438\", \"a65556\", \"d29288\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"7204e19f-8bc6-50cf-b61d-43642dce3a8f\", \"warpFraction\": 0.119, \"widthCm\": 0.96}");
createNode bump2d -n "MaterialAlveolarCutImpression";
	rename -uid "B25CA9EA-7643-E03B-7512-DEBA99CEF31B";
	setAttr ".bd" 0.057399999350309372;
createNode shadingEngine -n "MaterialAlveolarCutCasting";
	rename -uid "4D6FF1A7-F34A-6983-EEB5-AD8A323B05E6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "4EFCB53A-2A45-BC16-53AA-6D8C8862B3F6";
createNode polyCube -n "polyCube7";
	rename -uid "3D99013B-DE45-15CF-AB5E-F0B6F6AF1A7B";
	setAttr ".w" 0.96;
	setAttr ".h" 0.1628;
	setAttr ".d" 0.74;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel7";
	rename -uid "0B3B5255-2C4A-6B0F-83CB-73BD586E0F35";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialAlveolarCutRead";
	rename -uid "721A0022-7E4D-DEE6-71F4-4BB29399705E";
	setAttr ".i1" -type "float3" 0.44824257 0.39406502 1 ;
createNode ramp -n "MaterialPortalVeilBreadth";
	rename -uid "BACE1634-3243-3C29-F7B9-FF9FD41F1BFC";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPortalVeilBreadthFrame";
	rename -uid "98315476-7148-2B52-4B86-B1BD3CD95C33";
createNode ramp -n "MaterialPortalVeilLength";
	rename -uid "45F88684-EF40-A9AB-BD1C-EA99E7DCA4EE";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPortalVeilLengthFrame";
	rename -uid "60E918E4-B141-C795-47C1-8BA01E85DB9D";
createNode noise -n "MaterialPortalVeilLobularShape";
	rename -uid "21C12427-574E-DA0A-D3E0-16B594B854D1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPortalVeilLobularShapeMatrix";
	rename -uid "B22C5098-154D-F7F2-BF22-37AF2541B17D";
	setAttr ".of" -type "float2" 0.013275146 0.7895813 ;
	setAttr ".r" 26;
createNode noise -n "MaterialPortalVeilFlank";
	rename -uid "B9AA9B71-1A44-0ABA-0192-5F9C249960AF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPortalVeilFlankMatrix";
	rename -uid "6154B453-CC4A-EEE5-8115-31B08C8622D0";
	setAttr ".re" -type "float2" 21 13 ;
	setAttr ".of" -type "float2" 0.4181366 0.13935852 ;
	setAttr ".r" -26;
createNode noise -n "MaterialPortalVeilIslets";
	rename -uid "121BF417-3E49-AD8C-83E4-BE859C735483";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 16;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPortalVeilIsletsMatrix";
	rename -uid "8EC6EE2C-F944-4C38-F37F-CAB1C6A9D8BF";
	setAttr ".re" -type "float2" 18 11 ;
	setAttr ".of" -type "float2" 0.19061279 0.67376709 ;
createNode noise -n "MaterialPortalVeilSurface";
	rename -uid "3F559B27-7F42-3BC6-278E-BA88F8C24640";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPortalVeilSurfaceMatrix";
	rename -uid "A6CA62C5-3648-2379-45B9-18A50D4B478F";
	setAttr ".re" -type "float2" 20 3 ;
	setAttr ".of" -type "float2" 0.3658905 0.95741272 ;
	setAttr ".r" 26;
createNode clamp -n "MaterialPortalVeilSpineCurveLimit";
	rename -uid "4E98454C-2A42-00C3-2FD8-64ACF99EE06E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilSpineCurve";
	rename -uid "84CD65FA-6147-969D-CB6A-0BB3FC937525";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.53135371 0.53135371 0.53135371 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.44944099 0.44944099 0.44944099 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.38154143 0.38154143 0.38154143 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.29547963 0.29547963 0.29547963 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.17772239 0.17772239 0.17772239 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.10801915 0.10801915 0.10801915 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.22922619 0.22922619 0.22922619 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.53999543 0.53999543 0.53999543 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.81313747 0.81313747 0.81313747 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.88663763 0.88663763 0.88663763 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.84893107 0.84893107 0.84893107 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.78807575 0.78807575 0.78807575 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.64893585 0.64893585 0.64893585 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.41830212 0.41830212 0.41830212 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.20410086 0.20410086 0.20410086 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.10913742 0.10913742 0.10913742 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.14480498 0.14480498 0.14480498 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.25809133 0.25809133 0.25809133 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.38616687 0.38616687 0.38616687 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.48613992 0.48613992 0.48613992 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.54548436 0.54548436 0.54548436 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.58397269 0.58397269 0.58397269 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.63373172 0.63373172 0.63373172 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.68215644 0.68215644 0.68215644 ;
createNode plusMinusAverage -n "MaterialPortalVeilMeander";
	rename -uid "EECFDBB3-274A-28A6-89BC-0BA5D1A493C5";
	setAttr -s 3 ".i1[2]"  -0.082999997;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilMeander0";
	rename -uid "0B92292C-D543-77C2-87F6-B5BE43A33AE6";
	setAttr ".i2" 0.10956;
createNode multDL -n "MaterialPortalVeilMeander1";
	rename -uid "8AEBF053-4842-FFF9-F23F-ABA5C13373B2";
	setAttr ".i2" 0.056440000000000004;
createNode plusMinusAverage -n "MaterialPortalVeilMidline";
	rename -uid "697E2744-F941-539C-09BC-46A6E4B5A22C";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilMidline0";
	rename -uid "E1B801BB-9A4F-EEA2-477C-F58D0A640627";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialPortalVeilMidline1";
	rename -uid "D173BCD7-594D-2A7C-CB9D-3E887A68DFCD";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPortalVeilFromMain";
	rename -uid "CF001E1B-D64E-5F04-3354-85AD43B69751";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilFromMain0";
	rename -uid "6E0D5918-BE47-2172-8EC6-BCA3D9DC43F7";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilFromMain1";
	rename -uid "2E4460FE-C741-DE5E-BF3F-B4A0BE1B27D8";
	setAttr ".i2" -1;
createNode clamp -n "MaterialPortalVeilCentralLimit";
	rename -uid "C30B3FDD-434A-997F-81A5-7FA70B9B668F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilCentral";
	rename -uid "5CA70CF4-4249-E081-C6B1-A38DBE5ACF91";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4869999885559082;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5130000114440918;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot0At";
	rename -uid "BBE8081D-0F44-F6ED-8B3B-85BE54230420";
	setAttr -s 2 ".i1[1]"  -0.098403573;
createNode multDL -n "MaterialPortalVeilOffshoot0At0";
	rename -uid "21730B2C-B749-F348-4CD3-E384992993FA";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot0Fan";
	rename -uid "A799687A-BE42-818A-50C9-4D856849F805";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot0Delta";
	rename -uid "64172214-3C40-7D9C-9DC8-AEB860B24C6A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot0Delta0";
	rename -uid "BF16114A-024F-2231-F574-67B3FE89A756";
	setAttr ".i2" -0.57863618860156874;
createNode multDL -n "MaterialPortalVeilOffshoot0Delta1";
	rename -uid "CE290456-794B-02E2-737D-6AB0786D4937";
	setAttr ".i2" 0.35296807504695693;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot0Tangent";
	rename -uid "364B9157-0E44-C069-8C49-0FACD3B90D62";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPortalVeilOffshoot0Tangent0";
	rename -uid "B750C440-B644-6278-0453-879D17E584D5";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot0Across";
	rename -uid "6B93936A-A243-4730-E9E7-58838A0EFF9D";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot0Across0";
	rename -uid "06ADFBFB-B64D-6505-9451-C281116E3F9B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot0Across1";
	rename -uid "96841E15-BA44-E68C-72AF-F488BCCAF285";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPortalVeilOffshoot0Across2";
	rename -uid "91D2420B-5544-6CA8-CF07-989E26CC4791";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPortalVeilOffshoot0TipLimit";
	rename -uid "844AD828-0043-19F3-5C77-07B1C8387BD9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot0Tip";
	rename -uid "9AEF8DDB-654F-ED0B-9B5C-CAB08C4944B4";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49121114611625671;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50878888368606567;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPortalVeilOffshoot0EndLimit";
	rename -uid "66503434-3F41-C2E5-E2D1-5EBB8B557BD2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot0End";
	rename -uid "AE686838-0F45-7762-0D46-6492694CC588";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.69273293018341064;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPortalVeilOffshoot0Reach";
	rename -uid "41688E08-694A-B51F-843F-009A91F7D1CF";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot1At";
	rename -uid "1E9328C2-2A46-3D89-684F-96A2A355FADA";
	setAttr -s 2 ".i1[1]"  -0.3389098;
createNode multDL -n "MaterialPortalVeilOffshoot1At0";
	rename -uid "12AC481C-1449-CE6A-3BDC-03863AF07999";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot1Fan";
	rename -uid "C43904B6-3245-AF12-9704-65B482A6755F";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot1Delta";
	rename -uid "65296BA4-F849-87DE-D740-0A9547BEAD10";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot1Delta0";
	rename -uid "BD9B737A-2B45-EC51-7FB1-36BAEF9FD42F";
	setAttr ".i2" 1.1333658267544715;
createNode multDL -n "MaterialPortalVeilOffshoot1Delta1";
	rename -uid "34E36541-5441-C3B3-0AA5-0D9264805EBD";
	setAttr ".i2" -0.69135315432022759;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot1Tangent";
	rename -uid "951AAB44-C84C-9A1E-BF69-C18C48AD3664";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPortalVeilOffshoot1Tangent0";
	rename -uid "829048E5-5E4D-5F85-91AE-EBA62153067A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot1Across";
	rename -uid "ED27859C-214D-78E8-683A-B79999414065";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot1Across0";
	rename -uid "6BE0F909-F846-554F-FAEC-0DB9BA51A6ED";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot1Across1";
	rename -uid "DEAEE02C-8E4D-B1B3-9142-598183942787";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPortalVeilOffshoot1Across2";
	rename -uid "DE728AF3-C94D-D1CB-BB16-A0A64B03D2CF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPortalVeilOffshoot1TipLimit";
	rename -uid "DB26057E-9745-2303-43E5-2B919B6F48AF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot1Tip";
	rename -uid "8D1599EC-6446-AC58-0884-A7B664133BC6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49500173330307007;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50499826669692993;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPortalVeilOffshoot1EndLimit";
	rename -uid "AFD286C5-304C-0984-84FA-3CB469A531BF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot1End";
	rename -uid "216181DB-1342-5B8C-E9F8-32A6BEF6CE73";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.7088889479637146;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPortalVeilOffshoot1Reach";
	rename -uid "20CCAADC-2F44-35AC-BF5C-B9AC9135B422";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot2At";
	rename -uid "18E613E8-A74E-B63A-AA78-5DBB84C319DB";
	setAttr -s 2 ".i1[1]"  -0.53282559;
createNode multDL -n "MaterialPortalVeilOffshoot2At0";
	rename -uid "309F2FFB-494A-B145-98C2-62A31A88F8EC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot2Fan";
	rename -uid "11DA2875-8B48-1842-4308-9BA4B8FEE0EF";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot2Delta";
	rename -uid "8B893B09-B044-0F80-521E-28904B952F24";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot2Delta0";
	rename -uid "2E203D0D-B44D-9CE7-5F3C-51BD86E6AF89";
	setAttr ".i2" -1.1298490995245034;
createNode multDL -n "MaterialPortalVeilOffshoot2Delta1";
	rename -uid "28861BAA-984E-0435-3248-E7A570A590F7";
	setAttr ".i2" 0.68920795070994711;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot2Tangent";
	rename -uid "6AFB6AB1-5A45-82BE-9E98-FEA0DEE4E6DD";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPortalVeilOffshoot2Tangent0";
	rename -uid "52419675-9346-E322-4895-E0837EC8FA41";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot2Across";
	rename -uid "06DA7368-0B41-4C35-D046-2989C59E4145";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot2Across0";
	rename -uid "E7FF7289-2B4E-DE79-55A2-9286803BED1D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot2Across1";
	rename -uid "5B17C760-C948-8250-0218-9BBBFC5E8C06";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPortalVeilOffshoot2Across2";
	rename -uid "66C6982A-1440-4F48-DB89-4885EE669DDF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPortalVeilOffshoot2TipLimit";
	rename -uid "54FDE029-2247-B274-27E7-2BBC7D79875C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot2Tip";
	rename -uid "03CF1D0D-DD49-3D4E-D5C4-EC87EFBB376A";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49518319964408875;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50481683015823364;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPortalVeilOffshoot2EndLimit";
	rename -uid "23C3AB42-1048-1884-12CC-22AB88A94334";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot2End";
	rename -uid "EB7F5C2F-1440-2564-3FEA-158A69BD4503";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70710402727127075;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPortalVeilOffshoot2Reach";
	rename -uid "80A6A5B1-C945-1969-59AB-4491AB9217C0";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot3At";
	rename -uid "8315BD91-D44D-211B-D524-10885CC8E1B9";
	setAttr -s 2 ".i1[1]"  -0.74855542;
createNode multDL -n "MaterialPortalVeilOffshoot3At0";
	rename -uid "CE685952-C44A-4219-76B8-799C09D03BFB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot3Fan";
	rename -uid "7BC74029-C44B-5BB9-6D72-C9B5BC4D6EE7";
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot3Delta";
	rename -uid "6199EFBC-C949-4C61-FDE1-1587B32E8EE6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot3Delta0";
	rename -uid "CA3255AF-D947-1A48-3F7A-8F9C1EF73E7E";
	setAttr ".i2" 1.0040198198945447;
createNode multDL -n "MaterialPortalVeilOffshoot3Delta1";
	rename -uid "0437584A-FF4C-D77A-51EF-029268BC07C5";
	setAttr ".i2" -0.61245209013567226;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot3Tangent";
	rename -uid "320E5635-4542-256E-7AC2-9AB9CA395FDF";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialPortalVeilOffshoot3Tangent0";
	rename -uid "C930C40B-2447-6BEF-673A-2A8FEB303575";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPortalVeilOffshoot3Across";
	rename -uid "51B74673-8F4B-188C-56BB-C2B721CDE82A";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPortalVeilOffshoot3Across0";
	rename -uid "93D912AA-9A4C-FDAC-2F17-0CB7F5B114BF";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPortalVeilOffshoot3Across1";
	rename -uid "3D17C0CA-804E-9924-CCD1-D6908A56AEC3";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPortalVeilOffshoot3Across2";
	rename -uid "47125304-4B4E-3A5B-B908-F2B968F79620";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialPortalVeilOffshoot3TipLimit";
	rename -uid "0E3D84F5-F64B-ACD0-C1C2-9CB215AD05B5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot3Tip";
	rename -uid "3E87B3F9-BE4D-EC75-F0CD-B99660C23D8F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49495807290077209;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50504195690155029;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialPortalVeilOffshoot3EndLimit";
	rename -uid "68FED5F3-3D49-BD8E-A5F0-46A412D0E5AE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilOffshoot3End";
	rename -uid "BA049730-1241-70FA-EE42-54957A22F26E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68095582723617554;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialPortalVeilOffshoot3Reach";
	rename -uid "13EC97BD-A243-A6B5-8BA9-F9AA93713698";
createNode max -n "MaterialPortalVeilFork";
	rename -uid "CF99712B-8841-9908-F439-CB83E74FEAC5";
	setAttr -s 4 ".i";
	setAttr -s 4 ".i";
createNode max -n "MaterialPortalVeilTree";
	rename -uid "599DED28-B04D-685E-E235-E7A6EE798ABE";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialPortalVeilMembrane";
	rename -uid "28A986CB-854F-61D6-191A-A487C5C95FC0";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 6;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPortalVeilMembraneMatrix";
	rename -uid "9D065C24-AF47-3F28-0A7C-A0A49794C62F";
	setAttr ".re" -type "float2" 5 1 ;
	setAttr ".of" -type "float2" 0.27310181 0.019897461 ;
	setAttr ".r" 26;
createNode plusMinusAverage -n "MaterialPortalVeilThreads";
	rename -uid "B57D0584-6645-97FC-5B71-3FA7F7349AFA";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPortalVeilThreads0";
	rename -uid "04C1BBDE-8D4E-51C8-9BC2-FE9C0CE5BE69";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialPortalVeilThreads1";
	rename -uid "C24057F0-C949-DBFF-2117-62BE005DD055";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialPortalVeilAdherentLimit";
	rename -uid "3B81E0D8-8943-7D77-697C-2C8B2092890C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilAdherent";
	rename -uid "13F5C00C-334B-40EF-134F-D6AEE4F94F4D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialPortalVeilIslands";
	rename -uid "C7C0051D-9849-881F-FA38-DEB2D49BC407";
createNode plusMinusAverage -n "MaterialPortalVeilVeil";
	rename -uid "E1F5F745-044C-71DB-053A-9E8EEBDBBE03";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialPortalVeilVeil0";
	rename -uid "6EF8B4BC-A447-27A4-D649-A2974B24AF5D";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialPortalVeilVeil1";
	rename -uid "0A21B7BA-1D4E-5889-CC5C-83A92C54B231";
	setAttr ".i2" -0.15;
createNode multDL -n "MaterialPortalVeilVeil2";
	rename -uid "00001931-3D48-263C-F06B-1BB923BAC97A";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialPortalVeilVeil3";
	rename -uid "133FACED-9C45-3D5A-45A0-F49D66D61282";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialPortalVeilVeil4";
	rename -uid "97A80E04-3940-6CB7-BC39-19A41CE4EF09";
	setAttr ".i2" 0.061;
createNode plusMinusAverage -n "MaterialPortalVeilAbove";
	rename -uid "6D851406-C544-9CA1-BCDB-F7A83FA8F7D3";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialPortalVeilAbove0";
	rename -uid "787D9DC2-3B47-04B2-71C2-0884A1BEA733";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialPortalVeilAbove1";
	rename -uid "C4DA1075-394E-38A0-075C-E9923DAD53A2";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialPortalVeilAbove2";
	rename -uid "D61598F6-C74A-D11C-6A96-3AB06D1887B4";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialPortalVeilAbove3";
	rename -uid "5F6BE5A2-0B4B-F2F2-3626-32A3B07D5D18";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialPortalVeilAbove4";
	rename -uid "6D9FB1AA-304C-426B-DB51-099DCC5896FE";
	setAttr ".i2" 0.05246;
createNode multDL -n "MaterialPortalVeilAbove5";
	rename -uid "8EC1D680-F44C-2ABB-5622-CC9EC48F8075";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialPortalVeilWetness";
	rename -uid "8DC0D65C-1242-C609-C6FC-F6B0D450EA09";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialPortalVeilWetness0";
	rename -uid "F29E7B71-0549-8C95-C6CA-B5BBC42F0258";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialPortalVeilWetness1";
	rename -uid "EBCC1830-564D-3CA2-F80A-B2A6114C8245";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialPortalVeilWetness2";
	rename -uid "8621AD8B-934E-C7B6-AE62-588600011CC8";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialPortalVeilWetness3";
	rename -uid "4388050B-0F4A-4784-9DED-CBAA58F9E423";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialPortalVeilWetness4";
	rename -uid "8EB52741-DB49-1D6A-B04E-BE8FEEDE66ED";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialPortalVeilColourInputLimit";
	rename -uid "314E9EA0-3141-743A-66F7-3681CE92A904";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialPortalVeilReliefInputLimit";
	rename -uid "EBB89AA5-8142-1E0F-02FB-4F8D6BEAF190";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialPortalVeilFinishInputLimit";
	rename -uid "DBB6322E-204E-EE37-9D04-39A35908C9B6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPortalVeilBody";
	rename -uid "C843411D-3640-3ED1-5BFD-089D208D825E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.11697067 0.016807375 0.023153367 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.22322796 0.05780543 0.064803265 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.42869049 0.18782078 0.13286832 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.70837575 0.41788507 0.28744084 ;
createNode ramp -n "MaterialPortalVeilFinish";
	rename -uid "5F317F68-1244-4451-C23C-839B3BC0B206";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.40700001 0.40700001 0.40700001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.17299999 0.17299999 0.17299999 ;
createNode ramp -n "MaterialPortalVeilFieldSection";
	rename -uid "8EA485C3-404B-80DC-E567-D8A04E0BE5F3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialPortalVeil";
	rename -uid "165B9899-7A4F-F5FB-9066-CB93FDC57FC5";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.5100000000000002 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.58 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0153 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 14.837 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.644 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.122 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.406000018119812;
	setAttr ".specular_anisotropy" 0.1120000034570694;
	setAttr ".transmission" 0.45399999618530273;
	setAttr ".transmission_depth" 0.026900000000000004;
	setAttr ".subsurface" 0.24899999797344208;
	setAttr ".subsurface_scale" 0.096;
	setAttr ".coat" 0.18400000035762787;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [3.5100000000000002, 2.58, 0.0153], \"componentUuid\": \"1683f618-ef4b-5b19-b287-8c8af7626f9f\", \"composition\": \"Membrane over a dense capsule\", \"depthCm\": 0.0153, \"digest\": \"fd1cb94261da74b597762bef626a4fc5e5b82849d410acd8b11d4f5d1758c3e0\", \"domain\": \"surfaceHeight\", \"evidence\": \"Intact exterior is separate from a cut lobule. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Peritoneal covering\", \"fineMm\": 0.122, \"finish\": \"Cool grey mauve and amber cast on deep maroon\", \"heightCm\": 2.58, \"high\": 0.407, \"ior\": 1.406, \"key\": \"PortalVeil\", \"largeMm\": 14.837, \"layerUuid\": \"c8fb6356-b969-515a-92b2-9f796207593b\", \"liquid\": false, \"low\": 0.173, \"midMm\": 1.644, \"name\": \"Liver, folded outer membrane\", \"objectUuid\": \"d7e9d0bd-4d64-5e9b-bc34-64858888cdbc\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Smooth outer surface away from the bare area\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 26, \"aspect\": 1.153, \"axisWidth\": 0.013, \"count\": 4, \"fat\": 0.061, \"ratio\": 3.97, \"solidTransmission\": {\"amount\": 0.454, \"referenceMm\": 0.269}, \"strength\": 0.15, \"vertical\": true, \"warp\": 0.166}, \"seat\": \"04467512-ba53-5df3-9378-4740ab0720c1\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_veil\", \"runs\": 4, \"settings\": {\"anisotropy\": 0.112, \"coat\": 0.184, \"subsurface\": 0.249, \"subsurfaceMm\": 0.96}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/23-6-accessory-organs-in-digestion-the-liver-pancreas-and-gallbladder\"], \"structure\": \"Soft connective threads over broad changes in tone\", \"tones\": [\"60232a\", \"824448\", \"af7866\", \"dbad92\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"c0330e2f-6729-598b-82e6-0a3d0fdc1500\", \"warpFraction\": 0.166, \"widthCm\": 3.5100000000000002}");
createNode bump2d -n "MaterialPortalVeilImpression";
	rename -uid "A47738F1-8844-F72D-2424-9BA2163ED69C";
	setAttr ".bd" 0.015300000086426735;
createNode shadingEngine -n "MaterialPortalVeilCasting";
	rename -uid "7FFF48EB-414D-55DB-4083-979312609DD5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "80007525-A148-BC5B-33CF-9682EB8AD024";
createNode polyCube -n "polyCube8";
	rename -uid "99D47702-5246-4B67-1734-C2916B348FCE";
	setAttr ".w" 3.5100000000000002;
	setAttr ".h" 0.5676;
	setAttr ".d" 2.58;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel8";
	rename -uid "29AAEAAC-4E41-90BD-FF6F-27B327251EB2";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialPortalVeilRead";
	rename -uid "3DCA08E3-7742-AAD3-4B2D-00B3F211A3DF";
	setAttr ".i1" -type "float3" 0.38951477 0.28999493 1 ;
createNode ramp -n "MaterialRenalCapsuleBreadth";
	rename -uid "EBC132F2-264D-1D69-8751-769ABE8E0BE7";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialRenalCapsuleBreadthFrame";
	rename -uid "CD8FD532-E54C-C47F-6B61-06B5CE7374E2";
createNode ramp -n "MaterialRenalCapsuleLength";
	rename -uid "EE8087A8-A14B-F027-BDE9-D08263ACA5EE";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialRenalCapsuleLengthFrame";
	rename -uid "7239B2ED-9A48-1A75-67D3-4182D4123D14";
createNode noise -n "MaterialRenalCapsuleLobularShape";
	rename -uid "1B0BAE78-F144-9150-2BC0-C5ADA08FF666";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialRenalCapsuleLobularShapeMatrix";
	rename -uid "C1FD3F7C-3348-B3E8-46E7-C1935DFDB933";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.74885559 0.50791931 ;
	setAttr ".r" 43;
createNode noise -n "MaterialRenalCapsuleFlank";
	rename -uid "F08E4974-8E4B-BC5D-9F24-FC9E8C2A1445";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialRenalCapsuleFlankMatrix";
	rename -uid "E87E832A-964F-04EB-EFD7-65B194EFF592";
	setAttr ".re" -type "float2" 7 5 ;
	setAttr ".of" -type "float2" 0.28797913 0.82237244 ;
	setAttr ".r" -43;
createNode noise -n "MaterialRenalCapsuleIslets";
	rename -uid "C3D81D4D-554E-43C3-8E6E-27AB2D3E5EB8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialRenalCapsuleIsletsMatrix";
	rename -uid "AC0AB353-1949-7817-7B6A-C2AEA74CAECD";
	setAttr ".re" -type "float2" 168 125 ;
	setAttr ".of" -type "float2" 0.78244019 0.53860474 ;
createNode noise -n "MaterialRenalCapsuleSurface";
	rename -uid "19F53DED-1443-6189-46F0-168D321ACDB4";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialRenalCapsuleSurfaceMatrix";
	rename -uid "0E5C100F-EB45-FDDA-C1D5-42B8D638CCB7";
	setAttr ".re" -type "float2" 70 13 ;
	setAttr ".of" -type "float2" 0.13035583 0.96304321 ;
	setAttr ".r" 43;
createNode clamp -n "MaterialRenalCapsuleSpineCurveLimit";
	rename -uid "FB9A4056-364C-6246-E6C1-998123FE25F8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleSpineCurve";
	rename -uid "9A9CFC2D-784A-3014-FB97-CC96CDF68A11";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.35884684 0.35884684 0.35884684 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.47907275 0.47907275 0.47907275 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.63354856 0.63354856 0.63354856 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.76394838 0.76394838 0.76394838 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.81768721 0.81768721 0.81768721 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.76783007 0.76783007 0.76783007 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.6363942 0.6363942 0.6363942 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.49085763 0.49085763 0.49085763 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.37679359 0.37679359 0.37679359 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.25629529 0.25629529 0.25629529 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.10956322 0.10956322 0.10956322 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.082106307 0.082106307 0.082106307 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.31109327 0.31109327 0.31109327 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.6474973 0.6474973 0.6474973 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.83901572 0.83901572 0.83901572 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.85918409 0.85918409 0.85918409 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.82674265 0.82674265 0.82674265 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.78466696 0.78466696 0.78466696 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.6981504 0.6981504 0.6981504 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.55190772 0.55190772 0.55190772 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.37875986 0.37875986 0.37875986 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.23312186 0.23312186 0.23312186 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.16424747 0.16424747 0.16424747 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.19899468 0.19899468 0.19899468 ;
createNode plusMinusAverage -n "MaterialRenalCapsuleMeander";
	rename -uid "F3C4B2B4-3A44-9C44-1821-5A8FCA3509CE";
	setAttr -s 3 ".i1[2]"  -0.071500003;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleMeander0";
	rename -uid "9EB0FD7D-8C4A-196A-6ED0-D79AFA12EFA7";
	setAttr ".i2" 0.094379999999999992;
createNode multDL -n "MaterialRenalCapsuleMeander1";
	rename -uid "AC5FFA24-D34F-D848-5380-CC955479428A";
	setAttr ".i2" 0.04862;
createNode plusMinusAverage -n "MaterialRenalCapsuleMidline";
	rename -uid "F658F57E-3B4C-A168-39BB-C8A0338555C2";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleMidline0";
	rename -uid "4A8F68B9-3D44-075C-B9D5-D0845E0005D5";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialRenalCapsuleMidline1";
	rename -uid "BB100A7D-D44A-0B27-F4DD-B09F4763F7CC";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRenalCapsuleFromMain";
	rename -uid "90002F70-B84A-90F6-B2D4-F394104444EB";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleFromMain0";
	rename -uid "8B76EBF5-D143-C5D0-D32F-0ABDC0D482C2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleFromMain1";
	rename -uid "C3C8027A-8543-9A19-D699-A6B47361DD3B";
	setAttr ".i2" -1;
createNode clamp -n "MaterialRenalCapsuleCentralLimit";
	rename -uid "121AED94-DB42-9BB0-A688-CCBCDCBEF9DB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleCentral";
	rename -uid "C0E5A3A3-F642-CF26-B41C-159AF2CF92A7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4830000102519989;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51700001955032349;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot0At";
	rename -uid "225FB422-1C43-16ED-A6BF-D5BA73DD1F78";
	setAttr -s 2 ".i1[1]"  -0.096184477;
createNode multDL -n "MaterialRenalCapsuleOffshoot0At0";
	rename -uid "BC32D396-4F44-96D9-9D18-40A4A17608EE";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot0Fan";
	rename -uid "CA74159F-1A4A-1592-5582-31ACE6AB28F5";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot0Delta";
	rename -uid "0A378D55-B84C-6EDE-C46B-BFBD4B5B471D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot0Delta0";
	rename -uid "38195BE6-C044-39F7-DE23-9A8A757E19D7";
	setAttr ".i2" -1.2191569085128102;
createNode multDL -n "MaterialRenalCapsuleOffshoot0Delta1";
	rename -uid "63A52751-9442-6582-4DCF-EB97F3C4945E";
	setAttr ".i2" 0.74368571419281426;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot0Tangent";
	rename -uid "A20464E5-4349-C0AA-6BBF-EE8252A903C7";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialRenalCapsuleOffshoot0Tangent0";
	rename -uid "51905941-5045-371C-07DC-FD9710B16F53";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot0Across";
	rename -uid "4155957D-1A43-E811-C10F-0BA7CB25B435";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot0Across0";
	rename -uid "D09BF737-D14F-80DC-539B-F49878DFF096";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot0Across1";
	rename -uid "1DF9F9CF-B342-DD0C-8F63-FB8152E0A599";
	setAttr ".i2" -1;
createNode multDL -n "MaterialRenalCapsuleOffshoot0Across2";
	rename -uid "ACA5EAFB-044C-E787-8944-74A0C2604945";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialRenalCapsuleOffshoot0TipLimit";
	rename -uid "54EA187E-8D48-FFBB-9B53-31A7DC556D38";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot0Tip";
	rename -uid "B3EEEA47-2D46-D112-38C8-528F3D9B4712";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4922197163105011;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50778031349182129;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialRenalCapsuleOffshoot0EndLimit";
	rename -uid "D6DDCA8B-0840-2EAA-CB12-51A0E82851A7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot0End";
	rename -uid "40993223-E34B-E3F3-F9C9-C2A06954035E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66723078489303589;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialRenalCapsuleOffshoot0Reach";
	rename -uid "230058A9-6240-D744-8625-8286F5BF63A3";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot1At";
	rename -uid "C0E771D5-3144-EAE7-E3D6-B0AD677655B8";
	setAttr -s 2 ".i1[1]"  -0.26681745;
createNode multDL -n "MaterialRenalCapsuleOffshoot1At0";
	rename -uid "C8312227-7B4F-A556-5044-4BB7670C811C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot1Fan";
	rename -uid "EC8D7167-5A44-4229-A4FE-AB8F9FCD7F00";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot1Delta";
	rename -uid "645FE8C7-0041-062E-5A07-26A033E865B8";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot1Delta0";
	rename -uid "87402619-1D42-27D1-6CD0-FBBDEC4F1250";
	setAttr ".i2" 0.8808931744332833;
createNode multDL -n "MaterialRenalCapsuleOffshoot1Delta1";
	rename -uid "D9192A63-604A-B662-C176-CB8576D72C26";
	setAttr ".i2" -0.53734483640430275;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot1Tangent";
	rename -uid "4FB87462-B54D-3A6C-F3A9-2EB1A829A661";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialRenalCapsuleOffshoot1Tangent0";
	rename -uid "D6F46F7D-E04D-1931-7091-459CEECFED4F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot1Across";
	rename -uid "06EEE0C0-FC42-1942-9DA0-A7A308F866FC";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot1Across0";
	rename -uid "EC48E51C-FA42-7D64-608D-7B94B0993B7E";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot1Across1";
	rename -uid "EBDE6F35-2E4B-1A4E-2C1A-1EB1C74FC945";
	setAttr ".i2" -1;
createNode multDL -n "MaterialRenalCapsuleOffshoot1Across2";
	rename -uid "3DD20CFB-0941-4D5E-6933-FD849A9D3B8B";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialRenalCapsuleOffshoot1TipLimit";
	rename -uid "4A92DB51-604A-D7B3-CE1A-9394604AE682";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot1Tip";
	rename -uid "AF929294-934E-FEBB-14D9-27ACEEBF8989";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49204668402671814;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50795328617095947;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialRenalCapsuleOffshoot1EndLimit";
	rename -uid "ACDAAE3A-0F41-0C04-CD3C-E495E364D5D9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot1End";
	rename -uid "FA2835AE-3647-3161-C4B0-E6B91D60F00C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70822608470916748;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialRenalCapsuleOffshoot1Reach";
	rename -uid "B866A60E-804F-26B5-F5C0-E79403BD352E";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot2At";
	rename -uid "FD69C641-E346-A62F-ACFB-008B8021D6C5";
	setAttr -s 2 ".i1[1]"  -0.44701055;
createNode multDL -n "MaterialRenalCapsuleOffshoot2At0";
	rename -uid "4C64FD5C-B543-F85D-5E17-5A9B16C12FE2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot2Fan";
	rename -uid "4619B3F0-234E-81F7-4F08-50ABC4B11E5D";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot2Delta";
	rename -uid "00529542-594A-4A46-5690-AA99FCC7C1B4";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot2Delta0";
	rename -uid "EB569BE1-2543-D20C-F4EF-0B825A26B0DF";
	setAttr ".i2" -0.8495019290602186;
createNode multDL -n "MaterialRenalCapsuleOffshoot2Delta1";
	rename -uid "F9F04B8E-1A4C-A115-A93F-F4925B99341D";
	setAttr ".i2" 0.51819617672673335;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot2Tangent";
	rename -uid "3BED8CDA-9F4F-33C8-1EF7-FB8B9159FC60";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialRenalCapsuleOffshoot2Tangent0";
	rename -uid "C02DB7C4-BD48-C3B2-327F-C1B380DDEE90";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot2Across";
	rename -uid "3F69365B-B04B-FAE5-6CE3-CDBF39AE6F09";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot2Across0";
	rename -uid "60C92C8E-0C44-0C4B-5A1C-ED87A7BCDF4C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot2Across1";
	rename -uid "4FB0D376-B44E-AA4D-343E-34A417AA27C5";
	setAttr ".i2" -1;
createNode multDL -n "MaterialRenalCapsuleOffshoot2Across2";
	rename -uid "A651C783-DC4D-4315-FDFC-79969AF959EF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialRenalCapsuleOffshoot2TipLimit";
	rename -uid "A587EAA9-684D-7D3F-1F97-318222D697A6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot2Tip";
	rename -uid "2D8375BB-0941-F6B4-1046-3A94875AF16D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49187713861465454;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50812286138534546;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialRenalCapsuleOffshoot2EndLimit";
	rename -uid "5C40DDE9-E647-0FF2-C4E8-41BC8BE6F7D5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot2End";
	rename -uid "E323F5F7-8F48-F25B-4F86-9C817C2FD4D5";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.6858750581741333;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialRenalCapsuleOffshoot2Reach";
	rename -uid "4D4F4EE5-1042-49CF-BEF5-AE8025860978";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot3At";
	rename -uid "41444D1E-B449-B9D0-7A72-BCAFDE5337EC";
	setAttr -s 2 ".i1[1]"  -0.60203105;
createNode multDL -n "MaterialRenalCapsuleOffshoot3At0";
	rename -uid "74D0175C-584B-602C-C31D-79A0DB843F94";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot3Fan";
	rename -uid "FF5E05FF-0D41-7639-93AC-07B80CDA1543";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot3Delta";
	rename -uid "CA23A2F7-F244-C8D3-37A0-D7B8E17BFAE1";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot3Delta0";
	rename -uid "21087610-1B47-E701-3E63-DE9201041B10";
	setAttr ".i2" 1.1477914975609051;
createNode multDL -n "MaterialRenalCapsuleOffshoot3Delta1";
	rename -uid "39068345-F84F-F23A-66B3-A9BE04A7363A";
	setAttr ".i2" -0.70015281351215208;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot3Tangent";
	rename -uid "BF3BB873-5144-F6AB-AD73-C6BFF224A246";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialRenalCapsuleOffshoot3Tangent0";
	rename -uid "474A2791-AA4D-3637-EAFB-9396236D27BA";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot3Across";
	rename -uid "1D0A8938-5D40-490D-284A-588BC5462F54";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot3Across0";
	rename -uid "10AF3623-194A-0A5D-E9C5-9ABC69DB3CB8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot3Across1";
	rename -uid "BB00549C-1740-B58A-C7AA-B7BE63AAFCA4";
	setAttr ".i2" -1;
createNode multDL -n "MaterialRenalCapsuleOffshoot3Across2";
	rename -uid "0C177250-8E40-DE99-3D9F-C0AF78C00C3A";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialRenalCapsuleOffshoot3TipLimit";
	rename -uid "13D9EA4D-E740-AC23-329B-479406FF5D6B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot3Tip";
	rename -uid "EAF8DB24-204B-D45E-7344-C1809F63A0EA";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49012994766235352;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50987005233764648;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialRenalCapsuleOffshoot3EndLimit";
	rename -uid "BC4748AF-9C42-9ACD-5A70-0D9585BA74E0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot3End";
	rename -uid "F97717BA-2B4A-149E-5333-598E0843B8F4";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70235031843185425;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialRenalCapsuleOffshoot3Reach";
	rename -uid "3C12BAF9-D84C-982B-C190-C5A5E234FBEF";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot4At";
	rename -uid "A12A73C5-2B4E-52DF-D4B0-90B9360321B0";
	setAttr -s 2 ".i1[1]"  -0.75582218;
createNode multDL -n "MaterialRenalCapsuleOffshoot4At0";
	rename -uid "0ABFA466-1544-A109-B7A3-47897AF2B8DA";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot4Fan";
	rename -uid "A2C08979-E14A-7E5B-C38F-1EB1F89CE5BC";
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot4Delta";
	rename -uid "3F39A3D6-A740-21BC-0510-E281B414D5A0";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot4Delta0";
	rename -uid "AF52F82D-4345-77D7-27A9-9EAFA9BBA7A7";
	setAttr ".i2" -1.3231881059780222;
createNode multDL -n "MaterialRenalCapsuleOffshoot4Delta1";
	rename -uid "8A03A8EF-1B41-60E1-79DE-BCBBE051AA97";
	setAttr ".i2" 0.80714474464659347;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot4Tangent";
	rename -uid "BFE05E59-8E4A-64FF-10B1-E79CCA69CB0E";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialRenalCapsuleOffshoot4Tangent0";
	rename -uid "FB12306D-CE4B-F41E-F968-7AAA1874AF2B";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRenalCapsuleOffshoot4Across";
	rename -uid "DDBB097C-0E43-5CC0-3ED1-B480E77AB9AD";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRenalCapsuleOffshoot4Across0";
	rename -uid "F8433F32-1F46-44FB-FECC-E88EAB35D9A4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRenalCapsuleOffshoot4Across1";
	rename -uid "1B6322B2-3849-D1D2-3191-0E8C9CF7606F";
	setAttr ".i2" -1;
createNode multDL -n "MaterialRenalCapsuleOffshoot4Across2";
	rename -uid "798A7FD5-9C4D-4BED-B8EB-35BCECD066A1";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialRenalCapsuleOffshoot4TipLimit";
	rename -uid "A5122032-AE49-38BB-56FE-DE9FD2BA1929";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot4Tip";
	rename -uid "56642724-A149-F96E-686C-B5988E063E01";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49080368876457214;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50919628143310547;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialRenalCapsuleOffshoot4EndLimit";
	rename -uid "4BD45737-B541-A18C-2CFC-4186A8180DB8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleOffshoot4End";
	rename -uid "3E59FC98-1B47-269C-21C2-FD92E5565E91";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66735672950744629;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialRenalCapsuleOffshoot4Reach";
	rename -uid "C356B916-074E-2A69-7922-56A9FAC7A1CE";
createNode max -n "MaterialRenalCapsuleFork";
	rename -uid "16BB2C95-104C-D787-ECA9-C89F59E3E6BB";
	setAttr -s 5 ".i";
	setAttr -s 5 ".i";
createNode max -n "MaterialRenalCapsuleTree";
	rename -uid "15F084C2-2A48-30FA-7309-3C936E8104A0";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialRenalCapsuleMembrane";
	rename -uid "4B5027B9-724A-5AE9-8C1B-F48A7DB3E472";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialRenalCapsuleMembraneMatrix";
	rename -uid "0D1E4546-9342-67CE-CD52-1A829B7A9334";
	setAttr ".re" -type "float2" 19 2 ;
	setAttr ".of" -type "float2" 0.87724304 0.74919128 ;
	setAttr ".r" 43;
createNode plusMinusAverage -n "MaterialRenalCapsuleThreads";
	rename -uid "39FD7BDC-6740-C106-B406-028329399C98";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRenalCapsuleThreads0";
	rename -uid "5B07A049-E541-8B7F-B59B-019341A93AB2";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialRenalCapsuleThreads1";
	rename -uid "553B49A9-1044-160C-2E06-64A1F76D3729";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialRenalCapsuleAdherentLimit";
	rename -uid "87449CCA-E94E-47A9-2A99-C7B0350CE908";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleAdherent";
	rename -uid "6A6BBCBB-D941-C459-09C5-AF9D9CE97533";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialRenalCapsuleIslands";
	rename -uid "2943D22C-8D4C-0C12-1B8D-F4A9A0A6EC4F";
createNode plusMinusAverage -n "MaterialRenalCapsuleVeil";
	rename -uid "50F1B770-FB44-0265-0BF8-E8B55696679C";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialRenalCapsuleVeil0";
	rename -uid "BC5F0F39-DB41-F467-2BC1-199A7FF24547";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialRenalCapsuleVeil1";
	rename -uid "C07BB090-F644-555C-658F-AC9797403F03";
	setAttr ".i2" -0.228;
createNode multDL -n "MaterialRenalCapsuleVeil2";
	rename -uid "EC4BA6EA-7943-2F33-C0F8-F59D2122FC88";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialRenalCapsuleVeil3";
	rename -uid "1E75D39A-1D4C-9EFA-D8C3-B3A1B43571F2";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialRenalCapsuleVeil4";
	rename -uid "9EFE5EE8-4741-5009-50AD-2DAE7A993AF9";
	setAttr ".i2" 0.103;
createNode plusMinusAverage -n "MaterialRenalCapsuleAbove";
	rename -uid "DF70B870-4B46-5C6E-31BA-C38321A8B0D9";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialRenalCapsuleAbove0";
	rename -uid "FE597DDD-C343-E1C4-F038-299A459FAB3D";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialRenalCapsuleAbove1";
	rename -uid "E3AB5A49-E74C-AB1B-14A6-C981726BBDD7";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialRenalCapsuleAbove2";
	rename -uid "A9A9912C-4443-5039-FB45-919B5BC9F785";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialRenalCapsuleAbove3";
	rename -uid "3AC72DA5-ED47-B77D-F280-F3A0EEA2008A";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialRenalCapsuleAbove4";
	rename -uid "531743A4-054C-BCB6-CB12-70A8BC5FDE93";
	setAttr ".i2" 0.088579999999999992;
createNode multDL -n "MaterialRenalCapsuleAbove5";
	rename -uid "6B321703-2544-577D-B119-0FBDCDE58115";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialRenalCapsuleWetness";
	rename -uid "380805F2-4649-2F3D-BDA0-89898177D5AF";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialRenalCapsuleWetness0";
	rename -uid "7154C1F5-5140-0AD4-59C2-9B885D679B7E";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialRenalCapsuleWetness1";
	rename -uid "1F749C7D-9844-2B59-8AD8-97B7587C99B8";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialRenalCapsuleWetness2";
	rename -uid "00F8DF99-614B-02AA-48D6-D599446C3EDA";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialRenalCapsuleWetness3";
	rename -uid "23B51E26-2F4A-CD53-C5F4-7F88EC5EF8E8";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialRenalCapsuleWetness4";
	rename -uid "1939CCBC-4B44-A2FF-A68A-2683BB72CB89";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialRenalCapsuleColourInputLimit";
	rename -uid "B4414019-9042-01B9-666F-B3B84DD3CD2E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialRenalCapsuleReliefInputLimit";
	rename -uid "98B9A401-E746-7A34-29A5-028E4FA79859";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialRenalCapsuleFinishInputLimit";
	rename -uid "D795AC9B-B547-4B32-7099-EE9DC7393804";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRenalCapsuleBody";
	rename -uid "A62C8442-074A-189C-8755-7B97671569F7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.2158605 0.051269457 0.034339808 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.43415365 0.16513219 0.097587347 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.57758045 0.31854677 0.2158605 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.76815116 0.55834037 0.38642943 ;
createNode ramp -n "MaterialRenalCapsuleFinish";
	rename -uid "B11D8BE4-464A-16E5-B4B5-919F6D6341DB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.579 0.579 0.579 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.43849999 0.43849999 0.43849999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.29800001 0.29800001 0.29800001 ;
createNode ramp -n "MaterialRenalCapsuleFieldSection";
	rename -uid "4236C273-4245-8609-13E3-1782457DDF10";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialRenalCapsule";
	rename -uid "07502390-7F42-4EFA-A3D8-94B113780B7A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0144 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 7.644 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.326 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.107 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4210000038146973;
	setAttr ".specular_anisotropy" 0.25600001215934753;
	setAttr ".transmission" 0.375;
	setAttr ".transmission_depth" 0.023000000000000003;
	setAttr ".subsurface" 0.35899999737739563;
	setAttr ".subsurface_scale" 0.0417;
	setAttr ".coat" 0.059000000357627869;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [1.8, 1.6, 0.0144], \"componentUuid\": \"5a526d27-503f-5f5e-a390-a00d49ed2c5c\", \"composition\": \"Thin pale fibrous envelope over the cortex\", \"depthCm\": 0.0144, \"digest\": \"0a1c3bd79383d316bab53237109d988ca31c9ae2fd2a4f024becee48efc00540\", \"domain\": \"surfaceHeight\", \"evidence\": \"The capsule and deeper cortex are separate tissues. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Renal capsule\", \"fineMm\": 0.107, \"finish\": \"A pale amber membrane, darker at the bundle roots\", \"heightCm\": 1.6, \"high\": 0.579, \"ior\": 1.421, \"key\": \"RenalCapsule\", \"largeMm\": 7.644, \"layerUuid\": \"9429febf-08c5-55b1-a97a-02254d9ca8f2\", \"liquid\": false, \"low\": 0.298, \"midMm\": 1.326, \"name\": \"Kidney, capsule at outer curve\", \"objectUuid\": \"e1cf06e3-42c5-5106-9bff-6a5e7d3656d5\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"A lifted face at the outer convex margin\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 43, \"aspect\": 1.417, \"axisWidth\": 0.017, \"count\": 5, \"fat\": 0.103, \"ratio\": 7.311, \"solidTransmission\": {\"amount\": 0.375, \"referenceMm\": 0.23}, \"strength\": 0.228, \"vertical\": false, \"warp\": 0.143}, \"seat\": \"56b0679e-30b4-5d4d-bd20-47065d8d81ce\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_veil\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.256, \"coat\": 0.059, \"subsurface\": 0.359, \"subsurfaceMm\": 0.417}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/25-3-gross-anatomy-of-the-kidney\"], \"structure\": \"Short branches alongside splayed connective fibres\", \"tones\": [\"804034\", \"b07158\", \"c89980\", \"e3c5a7\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"a4b4f012-7de9-532b-bead-a95c1aa76393\", \"warpFraction\": 0.143, \"widthCm\": 1.8}");
createNode bump2d -n "MaterialRenalCapsuleImpression";
	rename -uid "05098FC2-6740-27BC-A067-AE9071857E09";
	setAttr ".bd" 0.014399999752640724;
createNode shadingEngine -n "MaterialRenalCapsuleCasting";
	rename -uid "9B352714-CE4F-3E17-61C3-9DBB59105106";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "673642D0-1D46-F443-7E4A-CCBA57FD2774";
createNode polyCube -n "polyCube9";
	rename -uid "01958E03-6F47-249B-D459-6C8CA5A6859E";
	setAttr ".w" 1.8;
	setAttr ".h" 0.35200000000000004;
	setAttr ".d" 1.6;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel9";
	rename -uid "31154726-DE46-E0E2-8EFF-E8876D7E3A1F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialRenalCapsuleRead";
	rename -uid "EFCF45E4-1544-9AA5-B8E0-12A56E15E780";
	setAttr ".i1" -type "float3" 0.35016719 0.36779478 1 ;
createNode ramp -n "MaterialCorticalPiaBreadth";
	rename -uid "E110D4B0-4845-1446-158B-52ACD8295055";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCorticalPiaBreadthFrame";
	rename -uid "B9B0A552-044A-5C43-0583-B09317C5BC21";
createNode ramp -n "MaterialCorticalPiaLength";
	rename -uid "D1DB6C56-5241-2401-2E84-1C9C96056557";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCorticalPiaLengthFrame";
	rename -uid "204BDE56-B34D-65BB-6BB4-51AE1D8F3689";
createNode noise -n "MaterialCorticalPiaLobularShape";
	rename -uid "7CC5E19D-9044-F2A4-E9C6-1495E43A97EE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCorticalPiaLobularShapeMatrix";
	rename -uid "78C493AE-3746-AC35-E7D4-3F9639757D4C";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.79333496 0.59729004 ;
	setAttr ".r" -17;
createNode noise -n "MaterialCorticalPiaFlank";
	rename -uid "B5C2BAB5-9B40-1B98-0A57-67B510A6D648";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCorticalPiaFlankMatrix";
	rename -uid "1041C28E-B74B-5D82-9F48-929BD3CADFB1";
	setAttr ".re" -type "float2" 8 5 ;
	setAttr ".of" -type "float2" 0.60794067 0.8926239 ;
	setAttr ".r" 17;
createNode noise -n "MaterialCorticalPiaIslets";
	rename -uid "CB4FED93-0E4D-5842-85CA-03AD2D58224C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCorticalPiaIsletsMatrix";
	rename -uid "5ADF3B3E-6F42-F32C-2573-C493D110CE68";
	setAttr ".re" -type "float2" 227 142 ;
	setAttr ".of" -type "float2" 0.021240234 0.014419556 ;
createNode noise -n "MaterialCorticalPiaSurface";
	rename -uid "D53EADD4-2A42-D58D-19B6-28A03A8E62EC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCorticalPiaSurfaceMatrix";
	rename -uid "DD0ACC20-A446-EDD0-0A47-B5A9EF415891";
	setAttr ".re" -type "float2" 19 3 ;
	setAttr ".of" -type "float2" 0.4344635 0.21632385 ;
	setAttr ".r" -17;
createNode clamp -n "MaterialCorticalPiaSpineCurveLimit";
	rename -uid "9CA31E9D-364C-9A9E-18BF-BAB21F51F4FB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaSpineCurve";
	rename -uid "913377CC-284A-6C8F-E187-A582D4D7D31D";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.078434639 0.078434639 0.078434639 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.043177392 0.043177392 0.043177392 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.098959051 0.098959051 0.098959051 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.2047829 0.2047829 0.2047829 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.32094073 0.32094073 0.32094073 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.43034166 0.43034166 0.43034166 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.55514985 0.55514985 0.55514985 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.73030555 0.73030555 0.73030555 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.91096711 0.91096711 0.91096711 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.93731737 0.93731737 0.93731737 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.72436225 0.72436225 0.72436225 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.44757268 0.44757268 0.44757268 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.32267779 0.32267779 0.32267779 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.31779206 0.31779206 0.31779206 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.31916943 0.31916943 0.31916943 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.35592419 0.35592419 0.35592419 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.4837341 0.4837341 0.4837341 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.6483798 0.6483798 0.6483798 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.74987161 0.74987161 0.74987161 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.74084514 0.74084514 0.74084514 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.63963491 0.63963491 0.63963491 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.49658421 0.49658421 0.49658421 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.36491567 0.36491567 0.36491567 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.28209653 0.28209653 0.28209653 ;
createNode plusMinusAverage -n "MaterialCorticalPiaMeander";
	rename -uid "3D2DD5E4-B146-A3C2-C1A8-969EA80701B6";
	setAttr -s 3 ".i1[2]"  -0.133;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaMeander0";
	rename -uid "26BB09AD-4F45-9E42-74D3-7481B91693C5";
	setAttr ".i2" 0.17556000000000002;
createNode multDL -n "MaterialCorticalPiaMeander1";
	rename -uid "58ED238B-D04A-50B0-31D9-3F9303B698E1";
	setAttr ".i2" 0.09044;
createNode plusMinusAverage -n "MaterialCorticalPiaMidline";
	rename -uid "46538BA2-EE4D-7E8D-F799-41920D76436A";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaMidline0";
	rename -uid "60A9CD75-6942-3901-E7C1-488BBE9BBDC6";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialCorticalPiaMidline1";
	rename -uid "4AF5FE57-6646-5712-02B0-DA8072BE6D85";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaFromMain";
	rename -uid "6D4A95C4-F740-430E-D835-C499EEB051D4";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaFromMain0";
	rename -uid "7BA7534D-F24B-8A98-62A6-EDA9C428DFFF";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaFromMain1";
	rename -uid "461ACE01-DB4A-F74C-BE39-2A955937BC74";
	setAttr ".i2" -1;
createNode clamp -n "MaterialCorticalPiaCentralLimit";
	rename -uid "6DB8349E-F54C-BDC5-8E32-D98A02AB11D3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaCentral";
	rename -uid "B7BA0971-624A-0ADA-5F0B-BD9E698397E0";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.460999995470047;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.53899997472763062;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot0At";
	rename -uid "821157F4-9045-5860-B166-BBB40795A5BE";
	setAttr -s 2 ".i1[1]"  -0.088043123;
createNode multDL -n "MaterialCorticalPiaOffshoot0At0";
	rename -uid "5F3449EA-D84C-2C1B-F4D3-9E93A6FD7167";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot0Fan";
	rename -uid "A55B2F22-3A43-E498-6DF7-3A8428081C35";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot0Delta";
	rename -uid "4A8876D6-D140-0971-6E60-2785D63D5BD6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot0Delta0";
	rename -uid "212E86F2-5541-7125-70E4-96A143C051D4";
	setAttr ".i2" -1.150385807517402;
createNode multDL -n "MaterialCorticalPiaOffshoot0Delta1";
	rename -uid "2C50FB38-F34D-230C-CBBB-469487AEA202";
	setAttr ".i2" 0.70173534258561521;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot0Tangent";
	rename -uid "7AF43C24-6140-D92D-1530-7D88131DC34E";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot0Tangent0";
	rename -uid "5BFD5DBF-3C4A-B8FB-83BC-A9AF54131DFF";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot0Across";
	rename -uid "FC7B8E9B-FA40-AED4-E638-F78E5943C821";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot0Across0";
	rename -uid "35C7AD4E-124A-3DD1-DB8D-3995A79495B9";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot0Across1";
	rename -uid "181FE55E-D044-2671-BD5B-EFAB7645444B";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot0Across2";
	rename -uid "66FFE425-B84A-41B7-2A30-F0B6A4501E01";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot0TipLimit";
	rename -uid "491A4B31-9C48-C88A-5BDE-4B95305570B0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot0Tip";
	rename -uid "86C5BC36-9B47-F36C-A889-C59BB86F4ABB";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47965335845947266;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52034664154052734;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot0EndLimit";
	rename -uid "03E7903A-0044-B577-442E-5CB498DCA679";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot0End";
	rename -uid "23D2CFF0-8A4E-72E5-C295-E3B73AD9C419";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72302901744842529;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot0Reach";
	rename -uid "40593CCA-B643-33C4-2DB5-80917BAB2066";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot1At";
	rename -uid "6B0434F1-2B40-E90D-92EB-14BAE68B336F";
	setAttr -s 2 ".i1[1]"  -0.17166279;
createNode multDL -n "MaterialCorticalPiaOffshoot1At0";
	rename -uid "67BEF320-0044-7956-31DE-1285E432586A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot1Fan";
	rename -uid "26E7F02F-A845-A81F-5999-32865C2F1CE9";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot1Delta";
	rename -uid "5FFDAEBA-7042-3416-C329-D6BAA267C610";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot1Delta0";
	rename -uid "78987825-AA46-D194-21D8-74A8843285B2";
	setAttr ".i2" 1.399865451737071;
createNode multDL -n "MaterialCorticalPiaOffshoot1Delta1";
	rename -uid "78CD81F2-F049-F47E-5AB3-A29445E5108A";
	setAttr ".i2" -0.85391792555961332;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot1Tangent";
	rename -uid "76900D4F-0144-970C-A400-0C8E870102A2";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot1Tangent0";
	rename -uid "0C00AF43-304F-0BC1-361F-A8B5F5E29EB7";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot1Across";
	rename -uid "9AF5F92E-A043-9382-FEA8-B4919C23D46A";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot1Across0";
	rename -uid "57C8ABB7-874C-68A5-8717-05A9D66ED3C0";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot1Across1";
	rename -uid "3CA8080E-3641-66B6-C299-F39273660B6B";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot1Across2";
	rename -uid "DA31607C-EB4D-130F-CE55-638CE23022B7";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot1TipLimit";
	rename -uid "7DFB6A2B-3B48-1900-B4EF-CAAE04139EBD";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot1Tip";
	rename -uid "3189536C-344C-92EC-A90D-7D82C10280B3";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47705459594726562;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52294540405273438;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot1EndLimit";
	rename -uid "E2B0B93D-A246-40C3-C7B2-21AE60C64A16";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot1End";
	rename -uid "DDFF5778-6E42-33FA-F4BE-3EA2964473F1";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66492438316345215;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot1Reach";
	rename -uid "4A89E60C-9D46-8195-1FAD-DBA11A5B64BE";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot2At";
	rename -uid "A6DEEC66-B547-1025-A72D-DC8D00A5B25B";
	setAttr -s 2 ".i1[1]"  -0.28526989;
createNode multDL -n "MaterialCorticalPiaOffshoot2At0";
	rename -uid "88F1F0B5-3945-64A6-CC81-D78540EA938C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot2Fan";
	rename -uid "EDDAC5BB-2044-8A83-49EB-2ABBED7273FB";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot2Delta";
	rename -uid "AA1B5F4E-E24B-B164-6796-E2AA7A2AD75B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot2Delta0";
	rename -uid "595E716B-2C42-F9E2-7ACC-4DB57B695AE9";
	setAttr ".i2" -0.76730716883600869;
createNode multDL -n "MaterialCorticalPiaOffshoot2Delta1";
	rename -uid "F3D01144-2848-05C0-0F98-218EF0E433C9";
	setAttr ".i2" 0.4680573729899653;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot2Tangent";
	rename -uid "9E166CFE-784E-F1D7-E953-189026098FB1";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot2Tangent0";
	rename -uid "224C33FE-FE4B-5828-5391-14ACFB504DF6";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot2Across";
	rename -uid "D5E2603F-4C42-E711-5A6B-9E9DAF9D6307";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot2Across0";
	rename -uid "AA4BC1C8-F84F-CA7D-1D9E-7BAFEBA33497";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot2Across1";
	rename -uid "63CF30B0-EF46-FF97-6E44-DBB99D2FB027";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot2Across2";
	rename -uid "A8BC8532-D542-D982-1944-E2822E30189F";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot2TipLimit";
	rename -uid "F54EE07E-AD4A-06C0-6889-8EBC3C6A8769";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot2Tip";
	rename -uid "9C0B15B4-DF4C-A0D4-1E2A-EC9D5A56AD1A";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47924470901489258;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52075529098510742;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot2EndLimit";
	rename -uid "0D93CA79-6C4B-36D8-3BD9-A8A199A31D36";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot2End";
	rename -uid "3FEAD3E3-B94D-A94C-4FCF-48A2B45416FE";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67935532331466675;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot2Reach";
	rename -uid "C9B063BD-F74D-1B8B-E8C4-A98FE915B770";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot3At";
	rename -uid "D201B015-7342-363D-BB31-F5A252C96881";
	setAttr -s 2 ".i1[1]"  -0.39417547;
createNode multDL -n "MaterialCorticalPiaOffshoot3At0";
	rename -uid "AE3CE05C-9348-F075-8325-7EB355C8345F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot3Fan";
	rename -uid "B0428F25-0E44-B948-86C7-FFB8E148EB60";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot3Delta";
	rename -uid "C9E7E582-5848-4490-2822-8B9A752EBB08";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot3Delta0";
	rename -uid "6DE92A95-C44E-0923-B727-ACB962D41BC1";
	setAttr ".i2" 1.5727634749023183;
createNode multDL -n "MaterialCorticalPiaOffshoot3Delta1";
	rename -uid "89E09E93-BC49-1D44-D877-02A328BA04F4";
	setAttr ".i2" -0.95938571969041408;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot3Tangent";
	rename -uid "C2619730-A14F-5BE4-84AF-3587306A9436";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot3Tangent0";
	rename -uid "28A0D5B2-1144-E878-9CB4-938F441A4706";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot3Across";
	rename -uid "959248F9-4A47-C1E2-CB95-C794E4AF7992";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot3Across0";
	rename -uid "A6A17BA8-8B40-AF5C-1987-CE92F84291B2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot3Across1";
	rename -uid "A3CCE85A-D24B-3B11-9BB8-EB9E53EA387C";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot3Across2";
	rename -uid "7B3A0FF6-2045-B4EC-04A1-1DBDD33E34BC";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot3TipLimit";
	rename -uid "7842097A-D845-9C75-C20C-C99E6A5DCF63";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot3Tip";
	rename -uid "0E66ECD6-3A40-41B3-D9FA-AA8CEB3CE7E6";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48210409283638;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51789587736129761;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot3EndLimit";
	rename -uid "45417B87-234B-9D61-EA38-939AF7EA3AF8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot3End";
	rename -uid "880895A0-6347-1A93-3651-3595EAB99488";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68609273433685303;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot3Reach";
	rename -uid "02796608-634D-6281-0B6E-96B669762FA5";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot4At";
	rename -uid "A21D629F-AD48-532B-AC3C-83ACA7AB5152";
	setAttr -s 2 ".i1[1]"  -0.46417028;
createNode multDL -n "MaterialCorticalPiaOffshoot4At0";
	rename -uid "08003075-C049-8743-95D0-4387CB321A46";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot4Fan";
	rename -uid "6037CBF1-3D4B-C1A2-0F1D-4493178710CC";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot4Delta";
	rename -uid "F99842F9-034D-61A7-2707-038BAEFF4D65";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot4Delta0";
	rename -uid "76D0CF70-8346-52F1-1CCD-6EA1A39D85FB";
	setAttr ".i2" -1.5752226886712353;
createNode multDL -n "MaterialCorticalPiaOffshoot4Delta1";
	rename -uid "C6267A2C-F644-A592-701B-319AA3B56084";
	setAttr ".i2" 0.96088584008945355;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot4Tangent";
	rename -uid "11470F6F-B944-ECD2-B885-008D67DE014D";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot4Tangent0";
	rename -uid "5F64F985-4948-B80F-1402-AB8468EB6B30";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot4Across";
	rename -uid "ECE69043-3441-5448-2A08-79BF4601601C";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot4Across0";
	rename -uid "B0444D20-6945-2AF2-C4F6-D687A5F61AEB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot4Across1";
	rename -uid "38371939-D048-51F6-2844-488618484A7E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot4Across2";
	rename -uid "FAE55EEA-954B-FA0E-F469-1E96697C8ECF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot4TipLimit";
	rename -uid "3ABB8269-E045-CAC0-B7BD-7C8846C42E02";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot4Tip";
	rename -uid "547F08F3-CD47-6079-DD8B-BAB26792613E";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47736850380897522;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52263152599334717;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot4EndLimit";
	rename -uid "84549572-6B44-0467-3DAE-BB9CD5F12965";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot4End";
	rename -uid "657C9BCF-5C40-5E1A-6039-ADB1B2F79CA6";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68775427341461182;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot4Reach";
	rename -uid "7622B9B4-EA49-4BEA-C0C2-60BB05D3530E";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot5At";
	rename -uid "9DEDC5AA-4D43-6D1D-58D9-7C9BCD86D425";
	setAttr -s 2 ".i1[1]"  -0.60036469;
createNode multDL -n "MaterialCorticalPiaOffshoot5At0";
	rename -uid "0254D51A-054F-73F6-F9BB-CBA21B6BED05";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot5Fan";
	rename -uid "4E84A4B7-EA49-B0F8-0D03-7394ED06786B";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot5Delta";
	rename -uid "BC0B86F7-8C47-8742-0A72-DF9FA451AAB8";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot5Delta0";
	rename -uid "CC683609-D945-DBBB-8DC4-0CA44260BA47";
	setAttr ".i2" 0.65510303451021257;
createNode multDL -n "MaterialCorticalPiaOffshoot5Delta1";
	rename -uid "BEA36870-FD4A-1108-3B36-77AA10E61C9C";
	setAttr ".i2" -0.39961285105122968;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot5Tangent";
	rename -uid "908AB74F-3042-D0AB-5D6D-059F213FAF4A";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot5Tangent0";
	rename -uid "24E8BC35-7F49-26BA-FDE7-2DA61554C236";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot5Across";
	rename -uid "9BAD68AE-AE40-5B3B-1D6C-489AF5A6331E";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot5Across0";
	rename -uid "03A674CA-5F40-E159-EC09-18BBD70F345F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot5Across1";
	rename -uid "E48818DF-0C4F-D268-7BD6-93BB2E62561E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot5Across2";
	rename -uid "196ECF64-EC4D-A1F9-3B05-ABB4DAA3E2E2";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot5TipLimit";
	rename -uid "E7E0B474-1C41-69CE-8A34-169966DB6CE0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot5Tip";
	rename -uid "68BF9869-E94C-1F67-1DD4-7DACAB824739";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48038861155509949;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51961135864257812;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot5EndLimit";
	rename -uid "31DE9577-124A-B3BA-AC69-D58324F89229";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot5End";
	rename -uid "DA49C983-8749-9884-9D66-6CA67E4A6EEE";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71302086114883423;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot5Reach";
	rename -uid "EADC82B8-ED48-17C6-2D3E-86B9FC548595";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot6At";
	rename -uid "FD376DF0-E347-97B8-B270-37AA9BC68A23";
	setAttr -s 2 ".i1[1]"  -0.65933639;
createNode multDL -n "MaterialCorticalPiaOffshoot6At0";
	rename -uid "64032880-984C-68EB-5FE1-71AD754AA735";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot6Fan";
	rename -uid "37BB069C-E74E-8272-00BA-2180A1BD1099";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot6Delta";
	rename -uid "9D0690D0-5F4B-E848-7A29-47B368EE5FA3";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot6Delta0";
	rename -uid "CF7E4F33-284F-4735-2FC9-128C344E9E1E";
	setAttr ".i2" -1.3324158817285376;
createNode multDL -n "MaterialCorticalPiaOffshoot6Delta1";
	rename -uid "DA17CC2E-B147-0614-D2B3-4BB553EFA4C6";
	setAttr ".i2" 0.81277368785440796;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot6Tangent";
	rename -uid "D33860F5-2C4E-130E-12B4-6FAF3771F3B6";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot6Tangent0";
	rename -uid "018C0DC7-E340-EF4C-C14F-138C6231B96F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot6Across";
	rename -uid "05284371-D647-B40D-483C-049F218C75DE";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot6Across0";
	rename -uid "01849831-DC43-32A6-D215-DBBD2ADB0006";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot6Across1";
	rename -uid "B872C46B-994D-FC7E-9148-07B5691251C4";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot6Across2";
	rename -uid "A701007E-FB45-45D3-7F78-1CA48AF3EC07";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot6TipLimit";
	rename -uid "05C99738-4841-F563-1FB4-CC9F2943CD9A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot6Tip";
	rename -uid "99B3A954-D147-DFA4-1A6A-57A3A9AAD524";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48405435681343079;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51594561338424683;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot6EndLimit";
	rename -uid "84E7ADDC-0D49-C73C-23FC-0E93C52836B9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot6End";
	rename -uid "5114553D-4B47-80E1-7706-649BC8B42ECF";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72179347276687622;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot6Reach";
	rename -uid "B5C1B110-DB47-47AC-2E85-82AA66451B3E";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot7At";
	rename -uid "112B3CB1-EE40-CD56-16B4-D6999D42E478";
	setAttr -s 2 ".i1[1]"  -0.77390724;
createNode multDL -n "MaterialCorticalPiaOffshoot7At0";
	rename -uid "6DDA9AA8-AD4C-028A-46CB-2DB1092F390A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot7Fan";
	rename -uid "9B197873-C54C-00EC-9221-658267CD1695";
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot7Delta";
	rename -uid "5678B6A2-FB43-680F-F41F-95B805FD360C";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot7Delta0";
	rename -uid "27465C7D-3C42-7EEB-F6BA-1ABCD0125321";
	setAttr ".i2" 1.244390243790483;
createNode multDL -n "MaterialCorticalPiaOffshoot7Delta1";
	rename -uid "A52AB86B-B94F-E0FA-6800-449AA7833F67";
	setAttr ".i2" -0.75907804871219464;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot7Tangent";
	rename -uid "D13C322C-CF4C-5389-7233-BDAC4456DF46";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCorticalPiaOffshoot7Tangent0";
	rename -uid "799E5D54-6B48-2863-1E35-9BA75E6B1B74";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCorticalPiaOffshoot7Across";
	rename -uid "C72F3F3E-A14F-2FDF-4386-4B8447ECE01C";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCorticalPiaOffshoot7Across0";
	rename -uid "0AF23715-474C-3E94-5B34-C5B1F3E22A8A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCorticalPiaOffshoot7Across1";
	rename -uid "E279D084-5048-6B37-15FE-EDA2A7EE63EE";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCorticalPiaOffshoot7Across2";
	rename -uid "907F79A4-D94F-A95B-7229-F6B2E72D668E";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCorticalPiaOffshoot7TipLimit";
	rename -uid "4B5DDE51-F146-BF80-E095-B4B417232BE5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot7Tip";
	rename -uid "5AEEC807-7F43-BBF0-D48F-64907DE0B40F";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.47708740830421448;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.52291262149810791;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCorticalPiaOffshoot7EndLimit";
	rename -uid "4D94DF87-CA47-511F-5A63-05BC08B37E29";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaOffshoot7End";
	rename -uid "92D4DB9E-A64E-CE10-4D63-AFB06F264066";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67934662103652954;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCorticalPiaOffshoot7Reach";
	rename -uid "A321BBB0-2C41-CB24-E6FE-7A9F54A43201";
createNode max -n "MaterialCorticalPiaFork";
	rename -uid "336A45C1-DA45-8645-4CF0-619184A759EF";
	setAttr -s 8 ".i";
	setAttr -s 8 ".i";
createNode max -n "MaterialCorticalPiaTree";
	rename -uid "FB0C95FE-5848-E46E-5B36-9996AEE05BCE";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialCorticalPiaMembrane";
	rename -uid "748364B5-E644-7961-783F-AEAE5A646814";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCorticalPiaMembraneMatrix";
	rename -uid "AB748D9C-CD41-6A32-D764-22BBEEAB449E";
	setAttr ".re" -type "float2" 17 5 ;
	setAttr ".of" -type "float2" 0.8112793 0.10881042 ;
	setAttr ".r" -17;
createNode plusMinusAverage -n "MaterialCorticalPiaThreads";
	rename -uid "4CC67A2F-4141-EEFB-F5FE-77BB07EBC24F";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCorticalPiaThreads0";
	rename -uid "BD709778-5342-4070-2E8A-9B9C49094E4A";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialCorticalPiaThreads1";
	rename -uid "78635DDA-6145-1F11-2E7E-8BBC20048575";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialCorticalPiaAdherentLimit";
	rename -uid "A35337C6-D741-DF68-156D-CCB4499172CC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaAdherent";
	rename -uid "B3450CD8-B048-5EF2-1050-61B7F6EDB8EB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialCorticalPiaIslands";
	rename -uid "C216C2D9-B844-740E-4C1E-45AE98EE66ED";
createNode plusMinusAverage -n "MaterialCorticalPiaVeil";
	rename -uid "C12F596B-F44D-4BAB-55F0-40AD6F609C1D";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCorticalPiaVeil0";
	rename -uid "01D1C704-A746-DC31-E536-5FB38F2744F8";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialCorticalPiaVeil1";
	rename -uid "DC2E8189-6D49-C188-E600-839E16B1C31C";
	setAttr ".i2" -0.642;
createNode multDL -n "MaterialCorticalPiaVeil2";
	rename -uid "F9565042-7240-2A3B-4C79-23A0A78CD1E5";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialCorticalPiaVeil3";
	rename -uid "237DCB49-A84C-D412-9B17-1FAC72E8842F";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialCorticalPiaVeil4";
	rename -uid "ED475979-8B45-930E-7794-86937C0E7B46";
	setAttr ".i2" 0.034;
createNode plusMinusAverage -n "MaterialCorticalPiaAbove";
	rename -uid "6E62BEEC-D54F-92AA-CFB8-E88A002777EC";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialCorticalPiaAbove0";
	rename -uid "CE557E8C-2643-7932-5527-A6A6B39459AD";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCorticalPiaAbove1";
	rename -uid "94CC0A5E-A741-B399-06C0-41ABE4DD8EB7";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialCorticalPiaAbove2";
	rename -uid "D10C0BCE-7146-76A6-506F-36AE9780C379";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialCorticalPiaAbove3";
	rename -uid "36045928-4E47-E73D-0837-62904D08F538";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialCorticalPiaAbove4";
	rename -uid "5D37D891-1644-2AC3-DF58-1EB67FBDDF96";
	setAttr ".i2" 0.029240000000000002;
createNode multDL -n "MaterialCorticalPiaAbove5";
	rename -uid "002A68D4-414B-A21B-9C57-C48DE8D5F017";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialCorticalPiaWetness";
	rename -uid "B2666266-B242-B542-B375-F6B60FA504C6";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCorticalPiaWetness0";
	rename -uid "05EFDB02-7640-8EB4-8873-438C82D08BA8";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialCorticalPiaWetness1";
	rename -uid "7A3FFF08-464B-509B-A73B-DE9E50ED22E3";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialCorticalPiaWetness2";
	rename -uid "89F685BF-2549-9CA5-D9A7-BDBFC757D382";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialCorticalPiaWetness3";
	rename -uid "D72857B0-144B-0718-A593-E7892ECDFE74";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialCorticalPiaWetness4";
	rename -uid "C58FC7D5-E54B-E679-E7DA-F6919729DF4B";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialCorticalPiaColourInputLimit";
	rename -uid "7091AB76-0340-F9A2-8E06-349F0D641BD9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCorticalPiaReliefInputLimit";
	rename -uid "38EBEBCA-5249-DEA6-BE1F-C3B23E587B9F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCorticalPiaFinishInputLimit";
	rename -uid "5FC7D700-DE46-2775-6ACA-D6AC68D55117";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCorticalPiaBody";
	rename -uid "6578302B-FA4D-648A-2713-B0B46F76CA24";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.13013647 0.011612245 0.015996294 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.31854677 0.095307469 0.066625938 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.54572445 0.28314874 0.20155625 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.7529422 0.46207699 0.34670407 ;
createNode ramp -n "MaterialCorticalPiaFinish";
	rename -uid "3B0A3153-E446-CF18-3649-A7A716EA57A1";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.41800001 0.41800001 0.41800001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.29049999 0.29049999 0.29049999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.163 0.163 0.163 ;
createNode ramp -n "MaterialCorticalPiaFieldSection";
	rename -uid "07136485-1147-3267-E2C7-54B134B52964";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCorticalPia";
	rename -uid "8B274408-C641-54E8-742C-D59F2F354160";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0228 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 12.834 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.322 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.141 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3980000019073486;
	setAttr ".specular_anisotropy" 0.079000003635883331;
	setAttr ".transmission" 0.64999997615814209;
	setAttr ".transmission_depth" 0.0172;
	setAttr ".subsurface" 0.30300000309944153;
	setAttr ".subsurface_scale" 0.038200000000000005;
	setAttr ".coat" 0.17200000584125519;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [3.2, 2.4, 0.0228], \"componentUuid\": \"cf3852cb-5bf7-5aad-a3ef-225badf860be\", \"composition\": \"Delicate membrane along the cortical surface\", \"depthCm\": 0.0228, \"digest\": \"13c7ec79ef92d40164112685be208e096a07e3bf751548f85132f8686799c615\", \"domain\": \"surfaceHeight\", \"evidence\": \"Pia lies very close to the convoluted surface. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Meninges\", \"fineMm\": 0.141, \"finish\": \"Grey blush cut by deeper purplish red vessels\", \"heightCm\": 2.4, \"high\": 0.418, \"ior\": 1.398, \"key\": \"CorticalPia\", \"largeMm\": 12.834, \"layerUuid\": \"0b5d7ac8-b265-5d6a-8f92-5a0019c0a829\", \"liquid\": false, \"low\": 0.163, \"midMm\": 1.322, \"name\": \"Brain, pia over a gyrus\", \"objectUuid\": \"d2a394b6-10ca-5388-ae0c-cf2d007c40ca\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Close to the cortical surface\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": -17, \"aspect\": 1.259, \"axisWidth\": 0.039, \"count\": 8, \"fat\": 0.034, \"ratio\": 2.69, \"solidTransmission\": {\"amount\": 0.65, \"referenceMm\": 0.172}, \"strength\": 0.642, \"vertical\": false, \"warp\": 0.266}, \"seat\": \"c18d7ffe-70a0-5930-9ffa-b434b630a2ea\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_veil\", \"runs\": 8, \"settings\": {\"anisotropy\": 0.079, \"coat\": 0.172, \"subsurface\": 0.303, \"subsurfaceMm\": 0.382}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/13-2-the-central-nervous-system\", \"https://openstax.org/books/anatomy-and-physiology/pages/13-3-circulation-and-the-central-nervous-system\"], \"structure\": \"A parent vessel and several tapering side vessels\", \"tones\": [\"651c22\", \"995749\", \"c3917c\", \"e1b59f\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"77925a91-4f0b-5299-8caa-382f4d998da8\", \"warpFraction\": 0.266, \"widthCm\": 3.2}");
createNode bump2d -n "MaterialCorticalPiaImpression";
	rename -uid "2AD661FE-6F49-9BC1-2A65-89AB56C3258A";
	setAttr ".bd" 0.022800000384449959;
createNode shadingEngine -n "MaterialCorticalPiaCasting";
	rename -uid "F4D62F4F-3B41-DDD3-D845-E7B797E66CFD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "286D17B1-AA46-8D1E-066D-0FA1D431F6F2";
createNode polyCube -n "polyCube10";
	rename -uid "402E9950-C144-FE6F-EA41-2EBA3EAAAFB8";
	setAttr ".w" 3.2;
	setAttr ".h" 0.528;
	setAttr ".d" 2.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel10";
	rename -uid "BA1A67B0-A841-1BA4-A80B-4AABD4881948";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCorticalPiaRead";
	rename -uid "6C348547-3C48-6743-DAD6-1C84A701276E";
	setAttr ".i1" -type "float3" 0.35100049 0.2820113 1 ;
createNode ramp -n "MaterialCranialDuraBreadth";
	rename -uid "7E340339-1144-FF1D-8400-3A9134D42065";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCranialDuraBreadthFrame";
	rename -uid "BE3FB00C-9544-0253-8174-6E82B52429BE";
createNode ramp -n "MaterialCranialDuraLength";
	rename -uid "6F0240C2-9048-9912-9F94-34992EDD96B7";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCranialDuraLengthFrame";
	rename -uid "98694D1B-0341-8F2A-C379-C3B8D5F6DF32";
createNode noise -n "MaterialCranialDuraLobularShape";
	rename -uid "A4D1F307-8D47-0699-FB2B-FA93E312864D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCranialDuraLobularShapeMatrix";
	rename -uid "C7B7771D-2D4A-6A5C-D736-D58A3AB29EB1";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.044616699 0.94520569 ;
	setAttr ".r" -49;
createNode noise -n "MaterialCranialDuraFlank";
	rename -uid "280388E5-1742-688B-C80A-36B891B5F368";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 6;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCranialDuraFlankMatrix";
	rename -uid "E49F8789-D24D-38BF-21D8-B5997CBCE6A2";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.67581177 0.1138916 ;
	setAttr ".r" 49;
createNode noise -n "MaterialCranialDuraIslets";
	rename -uid "D24F886D-404A-93A3-318B-659D817AD64F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCranialDuraIsletsMatrix";
	rename -uid "706E0935-B14D-6793-F173-38BE3EAE3D88";
	setAttr ".re" -type "float2" 277 186 ;
	setAttr ".of" -type "float2" 0.053436279 0.83444214 ;
createNode noise -n "MaterialCranialDuraSurface";
	rename -uid "CF00AE68-914E-FB00-D303-8DACBFB9185E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCranialDuraSurfaceMatrix";
	rename -uid "E2B56322-9949-7F9A-755C-A89B1893AFC5";
	setAttr ".re" -type "float2" 115 19 ;
	setAttr ".of" -type "float2" 0.74954224 0.33929443 ;
	setAttr ".r" -49;
createNode clamp -n "MaterialCranialDuraSpineCurveLimit";
	rename -uid "C3569DBC-3B4C-2FCA-29E7-D389B42A530E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraSpineCurve";
	rename -uid "74E14CCA-2A41-6572-D131-FEBE01C0E04F";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.51395643 0.51395643 0.51395643 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.72363114 0.72363114 0.72363114 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.80880171 0.80880171 0.80880171 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.85757971 0.85757971 0.85757971 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.85557622 0.85557622 0.85557622 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.70690751 0.70690751 0.70690751 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.44245684 0.44245684 0.44245684 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.20196205 0.20196205 0.20196205 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.081717059 0.081717059 0.081717059 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.082187384 0.082187384 0.082187384 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.15289135 0.15289135 0.15289135 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.24283865 0.24283865 0.24283865 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.32457757 0.32457757 0.32457757 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.40249205 0.40249205 0.40249205 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.50779372 0.50779372 0.50779372 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.66019154 0.66019154 0.66019154 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.79940921 0.79940921 0.79940921 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.78798211 0.78798211 0.78798211 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.58374536 0.58374536 0.58374536 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.36946481 0.36946481 0.36946481 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.32849014 0.32849014 0.32849014 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.39540067 0.39540067 0.39540067 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.44982821 0.44982821 0.44982821 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.53318721 0.53318721 0.53318721 ;
createNode plusMinusAverage -n "MaterialCranialDuraMeander";
	rename -uid "3916AA07-8D4D-0D1B-1592-69B742973BF7";
	setAttr -s 3 ".i1[2]"  -0.068000004;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraMeander0";
	rename -uid "683FA7CC-1345-916D-C17C-15ABDB3CF22F";
	setAttr ".i2" 0.08976;
createNode multDL -n "MaterialCranialDuraMeander1";
	rename -uid "AD9EF03B-8A4C-8A40-1EC1-15891E35C8C7";
	setAttr ".i2" 0.04624;
createNode plusMinusAverage -n "MaterialCranialDuraMidline";
	rename -uid "51B19DF0-BA4B-6E81-9412-AE8AB9DB5479";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraMidline0";
	rename -uid "F2CA7785-0C42-6E18-B0EB-50A88C4C0B56";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialCranialDuraMidline1";
	rename -uid "22CCFF25-7B46-FBD1-96A3-18989010E9D3";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCranialDuraFromMain";
	rename -uid "A0D5D24E-7C46-88DE-E3E4-E58B6C9293B4";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraFromMain0";
	rename -uid "946ACEFC-5D4F-7573-4F91-7FB97F534F01";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraFromMain1";
	rename -uid "EE36806D-5E41-25C8-DF97-7C8B0248E059";
	setAttr ".i2" -1;
createNode clamp -n "MaterialCranialDuraCentralLimit";
	rename -uid "3F70A32D-9F43-2C1A-BFEF-0C8D9DDB2B19";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraCentral";
	rename -uid "40262B40-D04E-89F8-ED44-3AB99E924962";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4830000102519989;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.51700001955032349;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot0At";
	rename -uid "E24719C2-A74F-0299-2AA9-1DAB75EAA63F";
	setAttr -s 2 ".i1[1]"  -0.096869029;
createNode multDL -n "MaterialCranialDuraOffshoot0At0";
	rename -uid "68F74C4A-2949-E218-25AB-A99E8EA2BF90";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot0Fan";
	rename -uid "A06F7015-594B-8C31-7A29-30BDF13B617C";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot0Delta";
	rename -uid "5FF3F45F-694D-7ECE-ED92-0F9474B3AC97";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot0Delta0";
	rename -uid "1CA49CDB-5E4D-2FF3-678E-48A4915497F4";
	setAttr ".i2" -0.82567163464047333;
createNode multDL -n "MaterialCranialDuraOffshoot0Delta1";
	rename -uid "E6D6E52A-AB4C-12AB-6436-5986364ADC7B";
	setAttr ".i2" 0.5036596971306887;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot0Tangent";
	rename -uid "7A90BFDA-674B-1172-15EB-7499172C1960";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCranialDuraOffshoot0Tangent0";
	rename -uid "7C3077B8-0D42-F33E-FEF7-2AA39AC2A189";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot0Across";
	rename -uid "DFCCE17D-7B4D-6540-B55B-D8973743785F";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot0Across0";
	rename -uid "AFCA3108-124A-88C4-D564-5A90BC09AC18";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot0Across1";
	rename -uid "11F7565A-674A-D05F-6B80-A4AF69EA556D";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCranialDuraOffshoot0Across2";
	rename -uid "BA2552F0-4746-E65E-5E57-7ABB43D3D860";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCranialDuraOffshoot0TipLimit";
	rename -uid "3179E168-4945-884B-3116-ECA062E82467";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot0Tip";
	rename -uid "88886CD2-7E41-94F3-B2D6-E4A823DB0351";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49242943525314331;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50757056474685669;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCranialDuraOffshoot0EndLimit";
	rename -uid "74DFCC0A-FC46-F6A7-9373-0CAF0C3E6362";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot0End";
	rename -uid "FA75DDE9-FE4D-2618-AF30-489B59258AB5";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66876143217086792;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCranialDuraOffshoot0Reach";
	rename -uid "7E6D935E-584F-557E-EBC5-3493602137E0";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot1At";
	rename -uid "03B7BD7C-744A-B5F8-29B3-69AF8794CB9E";
	setAttr -s 2 ".i1[1]"  -0.29578227;
createNode multDL -n "MaterialCranialDuraOffshoot1At0";
	rename -uid "D2048640-354E-E8E4-35E6-3FB960C2BF57";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot1Fan";
	rename -uid "9D7776F6-184F-41B4-2238-04A5A4136278";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot1Delta";
	rename -uid "C1412DE9-724B-DCB4-1F9B-8E88CDB56DFC";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot1Delta0";
	rename -uid "B240B7C5-7644-D2B2-4FCB-A9988B5EE120";
	setAttr ".i2" 1.498569624072019;
createNode multDL -n "MaterialCranialDuraOffshoot1Delta1";
	rename -uid "BF19F8EB-7448-3B31-194E-8EB074FE1261";
	setAttr ".i2" -0.91412747068393152;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot1Tangent";
	rename -uid "5F1E7FFD-3746-DE97-D392-75B6D464CAFA";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCranialDuraOffshoot1Tangent0";
	rename -uid "2E42E55A-DD44-322F-32DD-B18F290F1F2F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot1Across";
	rename -uid "996743CE-1B4D-BB8E-726C-74811EC7F0FC";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot1Across0";
	rename -uid "4C4D3D25-5945-814A-E0E0-2092B2189D63";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot1Across1";
	rename -uid "3CC29E23-8446-1A7B-9157-478F1D4C0295";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCranialDuraOffshoot1Across2";
	rename -uid "B0C464EF-A845-666C-632D-87AF84E809AF";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCranialDuraOffshoot1TipLimit";
	rename -uid "EE90347D-0241-E0A3-9F05-96B2EC8E76B6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot1Tip";
	rename -uid "65D4C8EC-AA43-7819-58DD-848D597B9EF4";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49130618572235107;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50869381427764893;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCranialDuraOffshoot1EndLimit";
	rename -uid "F0DD1EC7-8C4D-89BC-02CD-0488C0E3C01F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot1End";
	rename -uid "5ABEBABE-F24B-77BF-D3CD-25850103F08E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.67469030618667603;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCranialDuraOffshoot1Reach";
	rename -uid "11C15D4A-B247-6E0E-BDB0-A7A416863BEE";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot2At";
	rename -uid "E94EBB98-5248-FD0B-4E0F-3AA0922B13D4";
	setAttr -s 2 ".i1[1]"  -0.54798782;
createNode multDL -n "MaterialCranialDuraOffshoot2At0";
	rename -uid "AAD5394A-B54D-CDE9-FC7E-AAB7C327349D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot2Fan";
	rename -uid "3FB6EDF8-CF44-BE46-2250-BE9252FA28EB";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot2Delta";
	rename -uid "B93D5295-AF48-39AE-E18A-35BF4023C149";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot2Delta0";
	rename -uid "4749E781-AC45-5049-1367-F188F4181CCA";
	setAttr ".i2" -0.63412034559689578;
createNode multDL -n "MaterialCranialDuraOffshoot2Delta1";
	rename -uid "E09196B6-9B40-9AF6-00EC-3A876D6FF2BE";
	setAttr ".i2" 0.38681341081410642;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot2Tangent";
	rename -uid "FD28784F-E247-F8C7-EECA-DEB2238CDF3D";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCranialDuraOffshoot2Tangent0";
	rename -uid "35EBD37C-B54B-1BB7-0C64-0EA588FE6DFE";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot2Across";
	rename -uid "BF7CC243-AE4D-CFB8-2FFE-489BAF82759C";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot2Across0";
	rename -uid "FF0A8A43-F04A-5587-513C-41A4F04A7E2F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot2Across1";
	rename -uid "246BD8FA-BB4D-BEB5-F412-029E0BDCAC94";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCranialDuraOffshoot2Across2";
	rename -uid "CC055E03-D84B-8D41-4E5B-B1A137EF51F1";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCranialDuraOffshoot2TipLimit";
	rename -uid "80208986-6A46-C4AF-2370-A39929104BBE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot2Tip";
	rename -uid "FA6BEBEC-D34C-F821-6D70-088E8F24C643";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49028107523918152;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50971895456314087;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCranialDuraOffshoot2EndLimit";
	rename -uid "B01DD3C8-E547-F240-1303-3F8B283A6154";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot2End";
	rename -uid "8525BA29-4844-2224-B3A1-2BB893DD3C49";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.66586905717849731;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCranialDuraOffshoot2Reach";
	rename -uid "B3174330-DB4D-CFD7-151F-7F8CC7DD9040";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot3At";
	rename -uid "0EAA2D86-A54C-198E-F641-89A6E3725991";
	setAttr -s 2 ".i1[1]"  -0.74849999;
createNode multDL -n "MaterialCranialDuraOffshoot3At0";
	rename -uid "31707C29-2F43-3048-081B-ECA67A47FEBD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot3Fan";
	rename -uid "8622FA7B-A645-F796-3BB7-5AB341C8FEAE";
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot3Delta";
	rename -uid "9E81A0A8-CF4B-95CA-62AA-4996911DB08B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot3Delta0";
	rename -uid "F2FCE6B3-604B-71E7-0A0D-A78E60845CF1";
	setAttr ".i2" 1.5553391222806443;
createNode multDL -n "MaterialCranialDuraOffshoot3Delta1";
	rename -uid "E14EDFBF-B740-F7BF-CF92-279C3DF2767D";
	setAttr ".i2" -0.94875686459119302;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot3Tangent";
	rename -uid "4C074BC8-7140-6B61-248A-76AAC74D4EAD";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialCranialDuraOffshoot3Tangent0";
	rename -uid "11A2516A-1845-CA36-5F95-99925230B40A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCranialDuraOffshoot3Across";
	rename -uid "20474D8D-AF49-D418-532B-CFA34C345B62";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCranialDuraOffshoot3Across0";
	rename -uid "C6CD5DCF-6340-804D-43AF-1FA5C7CCB92C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCranialDuraOffshoot3Across1";
	rename -uid "CE7D38FB-394B-EF4F-DD2E-DCA14F43B2C7";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCranialDuraOffshoot3Across2";
	rename -uid "E870F312-BE4E-20DE-EE63-CA8F54F96809";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialCranialDuraOffshoot3TipLimit";
	rename -uid "DF51B53A-834D-C3C5-F693-BF8A2FF36EE8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot3Tip";
	rename -uid "22E93E82-3047-2A1E-DBFF-FD84C1AB0A43";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49324071407318115;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50675928592681885;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialCranialDuraOffshoot3EndLimit";
	rename -uid "F2271978-AF43-3874-C1D6-D3A8E9EF7A1F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraOffshoot3End";
	rename -uid "010F4312-F748-8F55-21E4-CA8470FF7D3D";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.72802430391311646;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialCranialDuraOffshoot3Reach";
	rename -uid "9A2AC7C9-8D47-AD66-5FC0-EABEEDB3E684";
createNode max -n "MaterialCranialDuraFork";
	rename -uid "5FF2F38E-8048-D972-E742-28B63D7EF612";
	setAttr -s 4 ".i";
	setAttr -s 4 ".i";
createNode max -n "MaterialCranialDuraTree";
	rename -uid "48F8CFAE-5F4D-B239-CC1D-5993CEA7F1D3";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialCranialDuraMembrane";
	rename -uid "B7F71E15-CF44-48A3-D3C3-D7BCE18934FC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCranialDuraMembraneMatrix";
	rename -uid "71D60F43-EB46-77B7-824C-27BD96A7499F";
	setAttr ".re" -type "float2" 13 1 ;
	setAttr ".of" -type "float2" 0.47357178 0.041915894 ;
	setAttr ".r" -49;
createNode plusMinusAverage -n "MaterialCranialDuraThreads";
	rename -uid "C18D34D3-D846-A7A2-2A4D-2D9024989B10";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCranialDuraThreads0";
	rename -uid "14F4B3AB-1244-49A7-2EA0-6DBAE7C978BF";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialCranialDuraThreads1";
	rename -uid "7DA8035C-E948-089D-BDE8-3BAC57AD529D";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialCranialDuraAdherentLimit";
	rename -uid "B50AF7DE-AD4D-ECB0-0230-A3AA2EEF1838";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraAdherent";
	rename -uid "2646A489-2C4B-8E82-EACB-B5868BACB422";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialCranialDuraIslands";
	rename -uid "9E378BCA-044C-F8F6-A285-9480E21F6BDD";
createNode plusMinusAverage -n "MaterialCranialDuraVeil";
	rename -uid "1E24FDAA-304E-2021-0E96-5084B45783FA";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCranialDuraVeil0";
	rename -uid "3C46C59D-4B4C-ACD7-1183-3EB0FDCB1985";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialCranialDuraVeil1";
	rename -uid "0D801672-AF4E-91ED-5F9C-7E8346498867";
	setAttr ".i2" -0.264;
createNode multDL -n "MaterialCranialDuraVeil2";
	rename -uid "C8C1B0D4-3748-531F-19B4-65A8EF279871";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialCranialDuraVeil3";
	rename -uid "FC73CC66-1941-F05D-795A-1F9196EF1174";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialCranialDuraVeil4";
	rename -uid "12944DD8-E340-EBC9-F1BA-2F8585D2D1F1";
	setAttr ".i2" 0.075;
createNode plusMinusAverage -n "MaterialCranialDuraAbove";
	rename -uid "3596D878-1347-2AFD-ED44-DBBE166C789F";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialCranialDuraAbove0";
	rename -uid "DE577D34-E84B-88E1-8161-1A99C057F773";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialCranialDuraAbove1";
	rename -uid "67806629-F947-A12A-F21E-959D958F5EE2";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialCranialDuraAbove2";
	rename -uid "57727C53-9C49-67B2-4B8B-66A600EE55E8";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialCranialDuraAbove3";
	rename -uid "C395CEFB-AB4D-71E5-2ABD-129D912E169B";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialCranialDuraAbove4";
	rename -uid "B2C437F0-444C-88CE-7BF9-419BFB38F888";
	setAttr ".i2" 0.0645;
createNode multDL -n "MaterialCranialDuraAbove5";
	rename -uid "B9CA148B-1B47-92E6-C2BC-C7A2A22BAA65";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialCranialDuraWetness";
	rename -uid "B1369196-AA4D-455C-B541-42BCF2016E7E";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialCranialDuraWetness0";
	rename -uid "02DFC0C1-2343-49B2-97F3-CEA135BA8D7C";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialCranialDuraWetness1";
	rename -uid "B4E87868-964E-9174-94CC-2181450968F1";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialCranialDuraWetness2";
	rename -uid "E2EC6FB3-D242-548C-4D15-18A6BE25E928";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialCranialDuraWetness3";
	rename -uid "A3898923-2444-7076-B683-4E9D1020D68C";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialCranialDuraWetness4";
	rename -uid "46CD783F-2544-60BF-954B-C4B20B89191F";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialCranialDuraColourInputLimit";
	rename -uid "0F8E10CC-2B48-623C-0F30-FCAD4722B29E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCranialDuraReliefInputLimit";
	rename -uid "C43E8F31-E442-B07D-3DE1-1380E778BA7C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCranialDuraFinishInputLimit";
	rename -uid "25BC00EB-944A-0BC6-21C0-E6B59E6C2CC1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCranialDuraBody";
	rename -uid "0806331E-2447-8AEB-94B4-0D97FBCB53DD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.18782078 0.086500458 0.056128491 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.38132602 0.19806932 0.13286832 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.66538727 0.43965718 0.29177064 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.7529422 0.63075715 0.50888133 ;
createNode ramp -n "MaterialCranialDuraFinish";
	rename -uid "6E17C6D2-204D-7EC3-7360-BDA0F028F5C7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.57300001 0.57300001 0.57300001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.42950001 0.42950001 0.42950001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.28600001 0.28600001 0.28600001 ;
createNode ramp -n "MaterialCranialDuraFieldSection";
	rename -uid "3EAF5A82-F34D-88E4-2420-D0B687342DD6";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCranialDura";
	rename -uid "31AFCC05-7841-7337-1E21-6DB25281A0D2";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.033100000000000004 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 10.74 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.679 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.112 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4240000247955322;
	setAttr ".specular_anisotropy" 0.39100000262260437;
	setAttr ".subsurface" 0.28400000929832458;
	setAttr ".subsurface_scale" 0.0318;
	setAttr ".coat" 0.057000000029802322;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [3.1, 2.5, 0.033100000000000004], \"componentUuid\": \"0eacc21a-a643-50f0-8536-2a10a6c88b91\", \"composition\": \"Dense sheet with a woven appearance\", \"depthCm\": 0.033100000000000004, \"digest\": \"a6e18f1660072dff558c226616269f9076411dfcf772a443a4fb685afa81b445\", \"domain\": \"surfaceHeight\", \"evidence\": \"The outer envelope is distinct from the adherent inner pia. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Meninges\", \"fineMm\": 0.112, \"finish\": \"Pearl grey and fine tawny mottling\", \"heightCm\": 2.5, \"high\": 0.573, \"ior\": 1.424, \"key\": \"CranialDura\", \"largeMm\": 10.74, \"layerUuid\": \"0dd1372c-22de-5302-a5f0-416b40afcbe1\", \"liquid\": false, \"low\": 0.286, \"midMm\": 1.679, \"name\": \"Brain, dense dura\", \"objectUuid\": \"90141bfe-cc2a-5c36-b8a3-3c03de98104f\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Below the cranial vault, superficial to the arachnoid\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": -49, \"aspect\": 1.672, \"axisWidth\": 0.017, \"count\": 4, \"fat\": 0.075, \"ratio\": 8.9, \"strength\": 0.264, \"vertical\": true, \"warp\": 0.136}, \"seat\": \"fd457161-1e04-5da8-a2e6-a7c23688e3bf\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_vascular\", \"runs\": 4, \"settings\": {\"anisotropy\": 0.391, \"coat\": 0.057, \"subsurface\": 0.284, \"subsurfaceMm\": 0.318}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology/pages/13-3-circulation-and-the-central-nervous-system\"], \"structure\": \"Orderly fibrous splay with sparse tributaries\", \"tones\": [\"785343\", \"a67b66\", \"d5b193\", \"e1d0bd\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"43813dff-480b-5e42-a237-f262ae487a16\", \"warpFraction\": 0.136, \"widthCm\": 3.1}");
createNode bump2d -n "MaterialCranialDuraImpression";
	rename -uid "EC68B816-6F47-1824-3B59-E196BB7AB96E";
	setAttr ".bd" 0.033100001513957977;
createNode shadingEngine -n "MaterialCranialDuraCasting";
	rename -uid "3B90BDB9-854F-E903-A7E3-E49D26695D37";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "FF53938D-BF49-33CC-DC0C-C4B5FD4CDDB3";
createNode polyCube -n "polyCube11";
	rename -uid "1F16AB18-6B42-4550-D83E-FD8D22ADA4FF";
	setAttr ".w" 3.1;
	setAttr ".h" 0.55;
	setAttr ".d" 2.5;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel11";
	rename -uid "A2FDE666-7A4D-9CD1-7291-ECB3368A7F8D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCranialDuraRead";
	rename -uid "4CB1AC2A-4940-A6CD-27B9-8F92554784AE";
	setAttr ".i1" -type "float3" 0.53155971 0.38804886 1 ;
createNode ramp -n "MaterialSplenicCoverBreadth";
	rename -uid "5E60D1C8-7548-93CF-4D4E-9492BA692A59";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSplenicCoverBreadthFrame";
	rename -uid "EA107592-8245-DF16-C411-1AA6B07A06F6";
createNode ramp -n "MaterialSplenicCoverLength";
	rename -uid "453CDF84-A34D-E75A-89E7-C5838C1DBA04";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSplenicCoverLengthFrame";
	rename -uid "70C2AA49-F944-D08B-5AC4-A18D72BC8E5C";
createNode noise -n "MaterialSplenicCoverLobularShape";
	rename -uid "D4CD3941-6E44-A922-8337-5B9554006959";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSplenicCoverLobularShapeMatrix";
	rename -uid "81B870A4-A046-D322-747F-44AF95AED385";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.10604858 0.086074829 ;
	setAttr ".r" 14.999999999999998;
createNode noise -n "MaterialSplenicCoverFlank";
	rename -uid "D2749BCA-A948-2F50-394A-4195C6540C77";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.88200002908706665;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSplenicCoverFlankMatrix";
	rename -uid "6524FE3B-3E4E-6D7F-AF92-79B511B50D3D";
	setAttr ".re" -type "float2" 19 11 ;
	setAttr ".of" -type "float2" 0.37983704 0.98394775 ;
	setAttr ".r" -14.999999999999998;
createNode noise -n "MaterialSplenicCoverIslets";
	rename -uid "90A84E86-9D42-FFBC-6867-E0835F131A55";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 42;
	setAttr ".d" 0.89099997282028198;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSplenicCoverIsletsMatrix";
	rename -uid "C0DC1049-DA45-DFAD-960E-67AC3AFF1A55";
	setAttr ".re" -type "float2" 5 3 ;
	setAttr ".of" -type "float2" 0.92332458 0.38717651 ;
createNode noise -n "MaterialSplenicCoverSurface";
	rename -uid "507E3C07-A641-4AC7-5FA1-E7ADC092D33E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSplenicCoverSurfaceMatrix";
	rename -uid "DE511A0F-194D-3D94-0D61-23B8F7740133";
	setAttr ".re" -type "float2" 87 13 ;
	setAttr ".of" -type "float2" 0.9903717 0.61254883 ;
	setAttr ".r" 14.999999999999998;
createNode clamp -n "MaterialSplenicCoverSpineCurveLimit";
	rename -uid "C1EB7E6F-494F-7270-F193-0B8171481503";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverSpineCurve";
	rename -uid "DAC91541-4F41-0A20-0658-C5AE8B1DB325";
	setAttr ".in" 2;
	setAttr -s 24 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.55806631 0.55806631 0.55806631 ;
	setAttr ".cel[1].ep" 0.043478261679410934;
	setAttr ".cel[1].ec" -type "float3" 0.61240911 0.61240911 0.61240911 ;
	setAttr ".cel[2].ep" 0.086956523358821869;
	setAttr ".cel[2].ec" -type "float3" 0.67331928 0.67331928 0.67331928 ;
	setAttr ".cel[3].ep" 0.1304347813129425;
	setAttr ".cel[3].ec" -type "float3" 0.69257194 0.69257194 0.69257194 ;
	setAttr ".cel[4].ep" 0.17391304671764374;
	setAttr ".cel[4].ec" -type "float3" 0.62517124 0.62517124 0.62517124 ;
	setAttr ".cel[5].ep" 0.21739129722118378;
	setAttr ".cel[5].ec" -type "float3" 0.48810059 0.48810059 0.48810059 ;
	setAttr ".cel[6].ep" 0.26086956262588501;
	setAttr ".cel[6].ec" -type "float3" 0.33794677 0.33794677 0.33794677 ;
	setAttr ".cel[7].ep" 0.30434781312942505;
	setAttr ".cel[7].ec" -type "float3" 0.23399436 0.23399436 0.23399436 ;
	setAttr ".cel[8].ep" 0.34782609343528748;
	setAttr ".cel[8].ec" -type "float3" 0.21744598 0.21744598 0.21744598 ;
	setAttr ".cel[9].ep" 0.39130434393882751;
	setAttr ".cel[9].ec" -type "float3" 0.29709753 0.29709753 0.29709753 ;
	setAttr ".cel[10].ep" 0.43478259444236755;
	setAttr ".cel[10].ec" -type "float3" 0.43689337 0.43689337 0.43689337 ;
	setAttr ".cel[11].ep" 0.47826087474822998;
	setAttr ".cel[11].ec" -type "float3" 0.57050812 0.57050812 0.57050812 ;
	setAttr ".cel[12].ep" 0.52173912525177002;
	setAttr ".cel[12].ec" -type "float3" 0.6653893 0.6653893 0.6653893 ;
	setAttr ".cel[13].ep" 0.56521737575531006;
	setAttr ".cel[13].ec" -type "float3" 0.76371628 0.76371628 0.76371628 ;
	setAttr ".cel[14].ep" 0.6086956262588501;
	setAttr ".cel[14].ec" -type "float3" 0.87431556 0.87431556 0.87431556 ;
	setAttr ".cel[15].ep" 0.65217393636703491;
	setAttr ".cel[15].ec" -type "float3" 0.85203755 0.85203755 0.85203755 ;
	setAttr ".cel[16].ep" 0.69565218687057495;
	setAttr ".cel[16].ec" -type "float3" 0.58739686 0.58739686 0.58739686 ;
	setAttr ".cel[17].ep" 0.73913043737411499;
	setAttr ".cel[17].ec" -type "float3" 0.25615278 0.25615278 0.25615278 ;
	setAttr ".cel[18].ep" 0.78260868787765503;
	setAttr ".cel[18].ec" -type "float3" 0.10354709 0.10354709 0.10354709 ;
	setAttr ".cel[19].ep" 0.82608693838119507;
	setAttr ".cel[19].ec" -type "float3" 0.12665251 0.12665251 0.12665251 ;
	setAttr ".cel[20].ep" 0.86956518888473511;
	setAttr ".cel[20].ec" -type "float3" 0.19260341 0.19260341 0.19260341 ;
	setAttr ".cel[21].ep" 0.91304349899291992;
	setAttr ".cel[21].ec" -type "float3" 0.2656489 0.2656489 0.2656489 ;
	setAttr ".cel[22].ep" 0.95652174949645996;
	setAttr ".cel[22].ec" -type "float3" 0.38417083 0.38417083 0.38417083 ;
	setAttr ".cel[23].ep" 1;
	setAttr ".cel[23].ec" -type "float3" 0.55278921 0.55278921 0.55278921 ;
createNode plusMinusAverage -n "MaterialSplenicCoverMeander";
	rename -uid "AC71A06E-0A4E-A362-5B1C-A3A546C9C78F";
	setAttr -s 3 ".i1[2]"  -0.086499996;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverMeander0";
	rename -uid "CBF7A7AD-5142-7C62-32D3-2290EA89D468";
	setAttr ".i2" 0.11418;
createNode multDL -n "MaterialSplenicCoverMeander1";
	rename -uid "52C21E10-BC46-3763-C98B-A29360D10B23";
	setAttr ".i2" 0.05882;
createNode plusMinusAverage -n "MaterialSplenicCoverMidline";
	rename -uid "3DC915AB-C049-3CF3-D989-8688C7E6C587";
	setAttr -s 3 ".i1[2]"  0.31400001;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverMidline0";
	rename -uid "D783C299-9947-F6F2-F244-749DAA9CE370";
	setAttr ".i2" 0.287;
createNode multDL -n "MaterialSplenicCoverMidline1";
	rename -uid "DCC35A3F-3541-F97E-01C8-99A8C0BA1E58";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSplenicCoverFromMain";
	rename -uid "828DA1D3-B743-E3A7-4C29-AB98A14A9BB2";
	setAttr -s 3 ".i1[2]"  0.5;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverFromMain0";
	rename -uid "5C96BDEE-4043-643F-CCF7-9EB44450AD60";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverFromMain1";
	rename -uid "3A6665BE-E34D-5EC3-4F79-D188694191F3";
	setAttr ".i2" -1;
createNode clamp -n "MaterialSplenicCoverCentralLimit";
	rename -uid "9DCE225A-AC40-8075-7707-AABD08E8256D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverCentral";
	rename -uid "56BEFAFB-F947-6443-5424-8188D64D5FDA";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.4869999885559082;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5130000114440918;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot0At";
	rename -uid "1962327F-C448-E3D0-20A0-58B9D705579D";
	setAttr -s 2 ".i1[1]"  -0.10907867;
createNode multDL -n "MaterialSplenicCoverOffshoot0At0";
	rename -uid "D2371A1F-774D-5D4C-EE84-C4A160BDB5CD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot0Fan";
	rename -uid "B27DE5CD-E84F-9E7D-8F98-1D99E0045239";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot0Delta";
	rename -uid "9D112B5E-A04E-0247-DA09-43B5E0C7A134";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot0Delta0";
	rename -uid "49832C41-A74E-428E-597B-17A5311CEAA6";
	setAttr ".i2" -1.3358088846722764;
createNode multDL -n "MaterialSplenicCoverOffshoot0Delta1";
	rename -uid "908AE400-2349-1205-7881-FEA7569F5EC7";
	setAttr ".i2" 0.81484341965008855;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot0Tangent";
	rename -uid "438B287C-3940-151F-B314-03AB24799184";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialSplenicCoverOffshoot0Tangent0";
	rename -uid "DA619C74-1A4B-DFF7-9306-B0AD569F1715";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot0Across";
	rename -uid "23D534B6-BE40-5967-16C7-E3B0FCD324AF";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot0Across0";
	rename -uid "2756D857-3C4A-5408-5D2A-AA9F554F7215";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot0Across1";
	rename -uid "2A3D6B92-F445-7FB3-202C-9797EAD25081";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSplenicCoverOffshoot0Across2";
	rename -uid "A9AEBFB3-C742-7999-A83A-928908A34904";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialSplenicCoverOffshoot0TipLimit";
	rename -uid "2EE69E76-EF46-9D80-85B2-07A62660BDEF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot0Tip";
	rename -uid "AFB25F34-204C-CD21-D947-88BB9C58D8A7";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49213075637817383;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50786924362182617;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSplenicCoverOffshoot0EndLimit";
	rename -uid "4F46565C-A449-E1E7-FBCC-2FA05C165D2D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot0End";
	rename -uid "3E3D293B-C344-6805-7234-FF947CD7780C";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.6704145073890686;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialSplenicCoverOffshoot0Reach";
	rename -uid "2431255F-BF47-6EC2-227E-CEAECD122DB6";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot1At";
	rename -uid "203BEA6B-9F46-CA95-5502-A685BB57547B";
	setAttr -s 2 ".i1[1]"  -0.26031545;
createNode multDL -n "MaterialSplenicCoverOffshoot1At0";
	rename -uid "E0924E33-024C-34BE-4ED4-16B33F6AC7CF";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot1Fan";
	rename -uid "D965052A-8940-120A-C024-0394E2397DAB";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot1Delta";
	rename -uid "056AB12F-574C-0D5C-821D-5BBB4F14F5E1";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot1Delta0";
	rename -uid "2FB05B00-4C42-9608-2495-39AD67629C9C";
	setAttr ".i2" 1.3711982142773098;
createNode multDL -n "MaterialSplenicCoverOffshoot1Delta1";
	rename -uid "1FCFAD1D-F640-DF07-40B2-71B72F85A158";
	setAttr ".i2" -0.83643091070915898;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot1Tangent";
	rename -uid "465A66F6-CC47-6C1A-6AFD-9497692975A2";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialSplenicCoverOffshoot1Tangent0";
	rename -uid "538C050F-3144-AFF0-3BC4-22A7209A4BD2";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot1Across";
	rename -uid "C96AEA40-1B4D-2E18-4D4B-9295D8046849";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot1Across0";
	rename -uid "E662109F-E842-EAD1-3803-1E8EB57DA077";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot1Across1";
	rename -uid "04E7CA59-2543-9005-CE5D-029F5BFFB5F1";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSplenicCoverOffshoot1Across2";
	rename -uid "97C7A67F-A44E-B509-4509-8085334570FD";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialSplenicCoverOffshoot1TipLimit";
	rename -uid "F7E48FEA-6F4F-E73F-E81D-98A294D0F069";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot1Tip";
	rename -uid "A2EF0DE8-364A-25F8-9C42-9D8EFB153D49";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49438017606735229;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50561982393264771;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSplenicCoverOffshoot1EndLimit";
	rename -uid "08A649DB-5147-88EB-7FC3-128EFCB6203B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot1End";
	rename -uid "7704B3E3-0244-A39F-3398-5792D595B9EE";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.68903511762619019;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialSplenicCoverOffshoot1Reach";
	rename -uid "D7F5B290-3245-B1FB-7545-B4893A733605";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot2At";
	rename -uid "39D71298-A343-A420-9B52-13A626768F6B";
	setAttr -s 2 ".i1[1]"  -0.43341509;
createNode multDL -n "MaterialSplenicCoverOffshoot2At0";
	rename -uid "83E39A10-F647-0BAB-1C8F-17ADED51B15A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot2Fan";
	rename -uid "8CC8B59E-6543-1FC4-1528-8C8ACC1CA1A5";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot2Delta";
	rename -uid "211DE782-AB46-6CF2-E87B-F59477D53CFF";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot2Delta0";
	rename -uid "54F2A848-0C44-F462-3333-B894D9E73944";
	setAttr ".i2" -0.67788549470421611;
createNode multDL -n "MaterialSplenicCoverOffshoot2Delta1";
	rename -uid "A6217FE6-6647-2F7F-FE3E-09843369E427";
	setAttr ".i2" 0.41351015176957184;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot2Tangent";
	rename -uid "4F554F49-6549-BF24-D974-51907DD37C08";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialSplenicCoverOffshoot2Tangent0";
	rename -uid "EF7E626A-0440-225C-3ECF-23994761C60A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot2Across";
	rename -uid "80C21B22-6343-8A08-0B1E-C994B3EE2D92";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot2Across0";
	rename -uid "43B955EB-1A4E-7405-C375-87B6CD6C18ED";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot2Across1";
	rename -uid "BC9BE693-FD49-8F81-3820-57A088B7EAF2";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSplenicCoverOffshoot2Across2";
	rename -uid "192D1BA4-F042-B242-33EC-99B412714A08";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialSplenicCoverOffshoot2TipLimit";
	rename -uid "0BCD6D46-614D-F7B3-2963-1496BBC5944E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot2Tip";
	rename -uid "9A37F3D9-034C-A580-3C2D-AABA72EF6815";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49305948615074158;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50694048404693604;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSplenicCoverOffshoot2EndLimit";
	rename -uid "296044EF-6B47-C00A-9899-FC8F608643E0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot2End";
	rename -uid "51D080FD-E64F-8671-0042-9D80FB54CF60";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.71406644582748413;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialSplenicCoverOffshoot2Reach";
	rename -uid "450BBA9B-2444-E147-C494-37878A8AC3D4";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot3At";
	rename -uid "69E36DA9-D448-F751-5D9B-E0AF6B9BFA15";
	setAttr -s 2 ".i1[1]"  -0.58373815;
createNode multDL -n "MaterialSplenicCoverOffshoot3At0";
	rename -uid "AE9E73A7-6041-7838-46D3-16A26C886574";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot3Fan";
	rename -uid "E6803421-3F42-B720-CDF5-41B75112719B";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot3Delta";
	rename -uid "D6FE7E7E-174C-1526-BC14-C2957C4F6F32";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot3Delta0";
	rename -uid "1DA42180-2840-3F1D-FD77-979BB45EFC78";
	setAttr ".i2" 1.0607448015621892;
createNode multDL -n "MaterialSplenicCoverOffshoot3Delta1";
	rename -uid "1AD4704B-3243-727F-0C06-FDAF30404E29";
	setAttr ".i2" -0.64705432895293535;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot3Tangent";
	rename -uid "9EF8C372-564C-4670-9605-C98FFFD256AA";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialSplenicCoverOffshoot3Tangent0";
	rename -uid "C3FD7ACF-DC45-E614-6542-98B654A555F9";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot3Across";
	rename -uid "0EA394DD-FE42-83F3-1ED2-F2BC662342F4";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot3Across0";
	rename -uid "E74FC464-E543-3841-2991-4EBEE8ADC9E4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot3Across1";
	rename -uid "09E5C0E9-5D4F-43F6-8A3E-4DB6FBEF3E51";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSplenicCoverOffshoot3Across2";
	rename -uid "62E8765A-924B-CC13-ADCC-0482E2AF97DB";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialSplenicCoverOffshoot3TipLimit";
	rename -uid "32733A1A-7D4C-9B87-9FA3-FBAD409A75A5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot3Tip";
	rename -uid "BC17FE08-6842-10D8-88CA-0598DD0B09D9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49453607201576233;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50546389818191528;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSplenicCoverOffshoot3EndLimit";
	rename -uid "8FE73983-9449-9A6B-0A11-338E94FB7AEB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot3End";
	rename -uid "8B660D40-FD40-4970-1DD5-A39CFC301A2E";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.70084118843078613;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialSplenicCoverOffshoot3Reach";
	rename -uid "D2469E62-B145-631F-6D94-24B47246F8DE";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot4At";
	rename -uid "EBA833DE-4F48-9C06-B72C-58AC8ADC71CF";
	setAttr -s 2 ".i1[1]"  -0.78048497;
createNode multDL -n "MaterialSplenicCoverOffshoot4At0";
	rename -uid "0F0A3D0F-A641-2738-0A1B-80A1BA1CCDF3";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot4Fan";
	rename -uid "BDFF56F6-D843-C1AA-DF79-FA8939628F3E";
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot4Delta";
	rename -uid "FAF7E115-EE48-E85E-CF7F-B897DEFABF52";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot4Delta0";
	rename -uid "B842F988-9648-B991-DB57-C68F96654ECE";
	setAttr ".i2" -0.83499631888339865;
createNode multDL -n "MaterialSplenicCoverOffshoot4Delta1";
	rename -uid "D0BC3924-B345-A956-DC52-C9881C729C37";
	setAttr ".i2" 0.50934775451887315;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot4Tangent";
	rename -uid "62DBB5AD-5744-3764-6033-40B15A0EFBC1";
	setAttr -s 2 ".i1[1]"  0.5;
createNode multDL -n "MaterialSplenicCoverOffshoot4Tangent0";
	rename -uid "52BE0BD9-924C-060B-F262-E38130DBFDB3";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSplenicCoverOffshoot4Across";
	rename -uid "5680C159-E345-B0CC-7D20-AFBB168456D7";
	setAttr -s 4 ".i1[3]"  -0.0040000002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSplenicCoverOffshoot4Across0";
	rename -uid "8E07377E-1146-A299-2E4E-6BB24FC933E0";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSplenicCoverOffshoot4Across1";
	rename -uid "BEA3D8D9-2644-DDC7-E2D9-5F8EB41871E5";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSplenicCoverOffshoot4Across2";
	rename -uid "593209EC-B44B-C9D5-B9FF-41B5A53F129D";
	setAttr ".i2" 0.008;
createNode clamp -n "MaterialSplenicCoverOffshoot4TipLimit";
	rename -uid "7FEE4EB3-554C-77C5-EA28-FE8DC5405928";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot4Tip";
	rename -uid "7E08A20C-BE4F-5A9A-3A9E-F6AC25F651BD";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.49344784021377563;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.50655215978622437;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSplenicCoverOffshoot4EndLimit";
	rename -uid "55C1AB70-854B-B262-279F-91939FACE4FE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverOffshoot4End";
	rename -uid "0F817F19-1944-D89F-B894-2F9E3C3DE3E4";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.48800000548362732;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[3].ep" 0.5899999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.81599998 0.81599998 0.81599998 ;
	setAttr ".cel[4].ep" 0.69880890846252441;
	setAttr ".cel[4].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[5].ep" 0.875;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialSplenicCoverOffshoot4Reach";
	rename -uid "0BFAB928-A949-B6E2-DEE7-ABB4631E2750";
createNode max -n "MaterialSplenicCoverFork";
	rename -uid "D7D15EE9-FE47-0331-8390-7DAB154C517B";
	setAttr -s 5 ".i";
	setAttr -s 5 ".i";
createNode max -n "MaterialSplenicCoverTree";
	rename -uid "94D7FCC8-2246-96E2-A3AA-8B9790497583";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode noise -n "MaterialSplenicCoverMembrane";
	rename -uid "3E99FB5B-454E-B30D-DEFA-1EB9681B9DA3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.92599999904632568;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSplenicCoverMembraneMatrix";
	rename -uid "9C796649-674E-FBE4-86FD-38A9EEE1DA93";
	setAttr ".re" -type "float2" 26 5 ;
	setAttr ".of" -type "float2" 0.80343628 0.8127594 ;
	setAttr ".r" 14.999999999999998;
createNode plusMinusAverage -n "MaterialSplenicCoverThreads";
	rename -uid "FC2976BC-0C4A-507D-73C7-D8B8B60E032D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSplenicCoverThreads0";
	rename -uid "6F197F95-DD4C-44B3-B6A5-51BE7CDA2D18";
	setAttr ".i2" 0.7;
createNode multDL -n "MaterialSplenicCoverThreads1";
	rename -uid "136722FD-2C46-FC55-CDC9-A6B1A91307BF";
	setAttr ".i2" 0.3;
createNode clamp -n "MaterialSplenicCoverAdherentLimit";
	rename -uid "BC643186-B14C-7F84-B3C5-B6A30EDEB17E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverAdherent";
	rename -uid "9301C032-A941-1627-EC9C-3F91E469C19D";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.094999999 0.094999999 0.094999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
	setAttr ".cel[3].ep" 0.67699998617172241;
	setAttr ".cel[3].ec" -type "float3" 0.79299998 0.79299998 0.79299998 ;
	setAttr ".cel[4].ep" 0.81999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.93900001 0.93900001 0.93900001 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialSplenicCoverIslands";
	rename -uid "06A5BB18-FB4E-7E8C-9D55-FD9B5F0BE73C";
createNode plusMinusAverage -n "MaterialSplenicCoverVeil";
	rename -uid "20549037-1B45-B6C5-28DD-D89400F7083D";
	setAttr -s 6 ".i1[5]"  0.23999999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialSplenicCoverVeil0";
	rename -uid "FD781BCE-D740-7DA6-3819-4EAA9C6B753B";
	setAttr ".i2" 0.313;
createNode multDL -n "MaterialSplenicCoverVeil1";
	rename -uid "89AD657D-CE46-91EE-0AB7-718488AEEE29";
	setAttr ".i2" -0.251;
createNode multDL -n "MaterialSplenicCoverVeil2";
	rename -uid "FF8B2EC6-DF4E-2E76-7654-59A143A71E06";
	setAttr ".i2" 0.139;
createNode multDL -n "MaterialSplenicCoverVeil3";
	rename -uid "9D6D30E5-6242-6B5F-541B-B785A6E690C3";
	setAttr ".i2" 0.202;
createNode multDL -n "MaterialSplenicCoverVeil4";
	rename -uid "07DACCCA-C944-98C9-940E-F79E2BF64E24";
	setAttr ".i2" 0.053;
createNode plusMinusAverage -n "MaterialSplenicCoverAbove";
	rename -uid "EB4051C8-3444-D267-CCFB-7A953C41CD80";
	setAttr -s 7 ".i1[6]"  0.07;
	setAttr -s 6 ".i1";
createNode multDL -n "MaterialSplenicCoverAbove0";
	rename -uid "CD033301-9840-E307-97D3-FC8B2B6D20E7";
	setAttr ".i2" 0.28;
createNode multDL -n "MaterialSplenicCoverAbove1";
	rename -uid "B235EA50-0F49-5447-D0AB-8B8087C0B3A4";
	setAttr ".i2" 0.273;
createNode multDL -n "MaterialSplenicCoverAbove2";
	rename -uid "54B6318F-8047-8D90-94EA-908CE00B843E";
	setAttr ".i2" 0.343;
createNode multDL -n "MaterialSplenicCoverAbove3";
	rename -uid "8ED71EC6-E34F-961B-CB86-4FA7C895F0DC";
	setAttr ".i2" 0.166;
createNode multDL -n "MaterialSplenicCoverAbove4";
	rename -uid "A311D50A-9345-1C9C-F4C7-A9BD36B7EFBC";
	setAttr ".i2" 0.045579999999999996;
createNode multDL -n "MaterialSplenicCoverAbove5";
	rename -uid "A084B1DF-F64A-1985-C374-4CBC98D94CAD";
	setAttr ".i2" 0.128;
createNode plusMinusAverage -n "MaterialSplenicCoverWetness";
	rename -uid "21997A1B-CB41-AC52-874E-B497C4172261";
	setAttr -s 6 ".i1[5]"  0.075999998;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialSplenicCoverWetness0";
	rename -uid "23435333-8845-7161-9757-4BB52484FD7F";
	setAttr ".i2" 0.381;
createNode multDL -n "MaterialSplenicCoverWetness1";
	rename -uid "D3DBB633-F142-21CF-0C3E-8B9B1DC6654F";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialSplenicCoverWetness2";
	rename -uid "A9D81962-5D46-0ABB-8A2D-EA8FA786D48F";
	setAttr ".i2" 0.292;
createNode multDL -n "MaterialSplenicCoverWetness3";
	rename -uid "550772A1-944F-5B64-FF18-E7A830B2222C";
	setAttr ".i2" 0.153;
createNode multDL -n "MaterialSplenicCoverWetness4";
	rename -uid "69222646-B244-C7F5-138A-3992CB4E4B33";
	setAttr ".i2" -0.067;
createNode clamp -n "MaterialSplenicCoverColourInputLimit";
	rename -uid "C86E83B8-F246-78C0-F170-41AEBE535392";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSplenicCoverReliefInputLimit";
	rename -uid "21F5CC56-B64C-D396-216D-2390679D9869";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSplenicCoverFinishInputLimit";
	rename -uid "70D90E2E-744B-E239-4C5F-46AEB005BC2F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSplenicCoverBody";
	rename -uid "1BCEDBF8-D848-FBA0-7D99-CF840A4090C3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.029556835 0.0091340588 0.020288562 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.076185383 0.020288562 0.033104766 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.17464741 0.048171826 0.064803265 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.30498731 0.10702311 0.11697067 ;
createNode ramp -n "MaterialSplenicCoverFinish";
	rename -uid "6D383BF0-7044-8D1F-F754-8597F8469491";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.40700001 0.40700001 0.40700001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.28999999 0.28999999 0.28999999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.17299999 0.17299999 0.17299999 ;
createNode ramp -n "MaterialSplenicCoverFieldSection";
	rename -uid "535229C2-C945-D94E-A98D-49A9BA8A2DE3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSplenicCover";
	rename -uid "6A6CA1D1-4740-C826-1DDC-FAB9693B9669";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.54 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.827 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0128 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 10.954 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.353 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.121 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.406000018119812;
	setAttr ".specular_anisotropy" 0.1120000034570694;
	setAttr ".transmission" 0.414000004529953;
	setAttr ".transmission_depth" 0.0298;
	setAttr ".subsurface" 0.24899999797344208;
	setAttr ".subsurface_scale" 0.096;
	setAttr ".coat" 0.18400000035762787;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Serosa\", \"cm\": [2.54, 1.827, 0.0128], \"componentUuid\": \"96d08e4c-8629-5a57-aecb-3377d42e33e5\", \"composition\": \"Connective envelope over dense blood-rich tissue\", \"depthCm\": 0.0128, \"digest\": \"87cc03df799759656600bb5c41e30569eef94b8acca66efde8d3fce35ab0ad27\", \"domain\": \"surfaceHeight\", \"evidence\": \"Trabeculae extend inward from the outer envelope. Original surface interpretation in the supplied local frame. Colours, optical properties, dimensions, widths and relief are authored approximations. No pressure, circulation, diagnosis or living motion is represented. A view belongs only on the listed face.\", \"family\": \"Splenic capsule\", \"fineMm\": 0.121, \"finish\": \"Deep plum with soft glints on the smoother surface\", \"heightCm\": 1.827, \"high\": 0.407, \"ior\": 1.406, \"key\": \"SplenicCover\", \"largeMm\": 10.954, \"layerUuid\": \"899ee29a-8281-50a6-af88-9cb2203ea8ca\", \"liquid\": false, \"low\": 0.173, \"midMm\": 1.353, \"name\": \"Spleen, taut capsule\", \"objectUuid\": \"21b72373-df23-5137-8ef2-17fbf1340c78\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+U is the long axis. +V traverses the face. +N is the exposed side of the specimen.\", \"placement\": \"Outer surface away from the hilum\", \"placementRules\": {\"opposite\": null, \"phase\": \"rest\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.5, 0.5], \"profile\": {\"angle\": 15, \"aspect\": 1.329, \"axisWidth\": 0.013, \"count\": 5, \"fat\": 0.053, \"ratio\": 3.46, \"solidTransmission\": {\"amount\": 0.414, \"referenceMm\": 0.298}, \"strength\": 0.251, \"vertical\": false, \"warp\": 0.173}, \"seat\": \"b4f97871-73cd-50cd-99ff-bab90fbaa855\", \"side\": 1, \"support\": null}, \"process\": \"study_organ_veil\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.112, \"coat\": 0.184, \"subsurface\": 0.249, \"subsurfaceMm\": 0.96}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/4-1-types-of-tissues\", \"https://openstax.org/books/anatomy-and-physiology-2e/pages/21-1-anatomy-of-the-lymphatic-and-immune-systems\"], \"structure\": \"Narrow vessel traces between folds\", \"tones\": [\"301827\", \"4e2733\", \"743e48\", \"965c60\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"0a69a5c5-cb92-5260-a3f5-3e644700b78c\", \"warpFraction\": 0.173, \"widthCm\": 2.54}");
createNode bump2d -n "MaterialSplenicCoverImpression";
	rename -uid "3361E6F3-ED48-43AD-5496-739650EB749E";
	setAttr ".bd" 0.012799999676644802;
createNode shadingEngine -n "MaterialSplenicCoverCasting";
	rename -uid "6546FB12-D04D-D291-0BFD-C897ED28F8E8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "F1DA0367-CE4E-B7C3-07B9-F1906270553D";
createNode polyCube -n "polyCube12";
	rename -uid "BD7BFCC4-9840-77AB-A44C-04A39EB4EB42";
	setAttr ".w" 2.54;
	setAttr ".h" 0.40194;
	setAttr ".d" 1.827;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel12";
	rename -uid "D5E7129C-FC43-4ED9-78C9-C8AFB11F6F0E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSplenicCoverRead";
	rename -uid "B392779D-0243-5860-3BDD-F289203B996F";
	setAttr ".i1" -type "float3" 0.12177796 0.28393012 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "9B016863-7F49-1DCE-8BD3-E3A3B758BEEC";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "B1E98CD8-814D-893A-CB9D-F7AAF8F4FCC5";
	setAttr ".b" -type "string" "playbackOptions -min 1 -max 120 -ast 1 -aet 200 ";
	setAttr ".st" 6;
select -ne :time1;
	setAttr ".o" 1;
	setAttr ".unw" 1;
select -ne :hardwareRenderingGlobals;
	setAttr ".otfna" -type "stringArray" 22 "NURBS Curves" "NURBS Surfaces" "Polygons" "Subdiv Surface" "Particles" "Particle Instance" "Fluids" "Strokes" "Image Planes" "UI" "Lights" "Cameras" "Locators" "Joints" "IK Handles" "Deformers" "Motion Trails" "Components" "Hair Systems" "Follicles" "Misc. UI" "Ornaments"  ;
	setAttr ".otfva" -type "Int32Array" 22 0 1 1 1 1 1
		 1 1 1 0 0 0 0 0 0 0 0 0
		 0 0 0 0 ;
	setAttr ".fprt" yes;
	setAttr ".rtfm" 3;
select -ne :renderPartition;
	setAttr -s 14 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 18 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 1564 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 287 ".tx";
select -ne :standardSurface1;
	setAttr ".bc" -type "float3" 0.40000001 0.40000001 0.40000001 ;
	setAttr ".sr" 0.5;
select -ne :openPBR_shader1;
	setAttr ".bc" -type "float3" 0.40000001 0.40000001 0.40000001 ;
	setAttr ".sr" 0.5;
select -ne :initialShadingGroup;
	setAttr ".ro" yes;
select -ne :initialParticleSE;
	setAttr ".ro" yes;
select -ne :defaultRenderGlobals;
	addAttr -ci true -h true -sn "dss" -ln "defaultSurfaceShader" -dt "string";
	setAttr ".dss" -type "string" "openPBR_shader1";
select -ne :defaultResolution;
	setAttr ".pa" 1;
select -ne :defaultColorMgtGlobals;
	setAttr ".cfe" yes;
	setAttr ".cfp" -type "string" "<MAYA_RESOURCES>/OCIO-configs/Maya2022-default/config.ocio";
	setAttr ".vtn" -type "string" "ACES 1.0 SDR-video (sRGB)";
	setAttr ".vn" -type "string" "ACES 1.0 SDR-video";
	setAttr ".dn" -type "string" "sRGB";
	setAttr ".wsn" -type "string" "ACEScg";
	setAttr ".otn" -type "string" "ACES 1.0 SDR-video (sRGB)";
	setAttr ".potn" -type "string" "ACES 1.0 SDR-video (sRGB)";
select -ne :hardwareRenderGlobals;
	setAttr ".ctrs" 256;
	setAttr ".btrs" 512;
connectAttr "polyBevel1.out" "MaterialGutVeilCouponShape.i";
connectAttr "polyBevel2.out" "MaterialGutBeadsCouponShape.i";
connectAttr "polyBevel3.out" "MaterialVentricularVeilCouponShape.i";
connectAttr "polyBevel4.out" "MaterialCoronaryBedCouponShape.i";
connectAttr "polyBevel5.out" "MaterialPleuralLustreCouponShape.i";
connectAttr "polyBevel6.out" "MaterialCostalFaceCouponShape.i";
connectAttr "polyBevel7.out" "MaterialAlveolarCutCouponShape.i";
connectAttr "polyBevel8.out" "MaterialPortalVeilCouponShape.i";
connectAttr "polyBevel9.out" "MaterialRenalCapsuleCouponShape.i";
connectAttr "polyBevel10.out" "MaterialCorticalPiaCouponShape.i";
connectAttr "polyBevel11.out" "MaterialCranialDuraCouponShape.i";
connectAttr "polyBevel12.out" "MaterialSplenicCoverCouponShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialGutVeilCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialGutBeadsCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialVentricularVeilCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCoronaryBedCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialPleuralLustreCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCostalFaceCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialAlveolarCutCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialPortalVeilCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialRenalCapsuleCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCorticalPiaCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCranialDuraCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSplenicCoverCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialGutVeilCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialGutBeadsCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialVentricularVeilCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCoronaryBedCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialPleuralLustreCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCostalFaceCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialAlveolarCutCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialPortalVeilCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialRenalCapsuleCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCorticalPiaCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCranialDuraCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSplenicCoverCasting.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "MaterialGutVeilBreadthFrame.o" "MaterialGutVeilBreadth.uv";
connectAttr "MaterialGutVeilBreadthFrame.ofs" "MaterialGutVeilBreadth.fs";
connectAttr "MaterialGutVeilLengthFrame.o" "MaterialGutVeilLength.uv";
connectAttr "MaterialGutVeilLengthFrame.ofs" "MaterialGutVeilLength.fs";
connectAttr "MaterialGutVeilLobularShapeMatrix.o" "MaterialGutVeilLobularShape.uv"
		;
connectAttr "MaterialGutVeilLobularShapeMatrix.ofs" "MaterialGutVeilLobularShape.fs"
		;
connectAttr "MaterialGutVeilFlankMatrix.o" "MaterialGutVeilFlank.uv";
connectAttr "MaterialGutVeilFlankMatrix.ofs" "MaterialGutVeilFlank.fs";
connectAttr "MaterialGutVeilIsletsMatrix.o" "MaterialGutVeilIslets.uv";
connectAttr "MaterialGutVeilIsletsMatrix.ofs" "MaterialGutVeilIslets.fs";
connectAttr "MaterialGutVeilSurfaceMatrix.o" "MaterialGutVeilSurface.uv";
connectAttr "MaterialGutVeilSurfaceMatrix.ofs" "MaterialGutVeilSurface.fs";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilSpineCurveLimit.ipr";
connectAttr "MaterialGutVeilSpineCurveLimit.opr" "MaterialGutVeilSpineCurve.v";
connectAttr "MaterialGutVeilMeander0.o" "MaterialGutVeilMeander.i1[0]";
connectAttr "MaterialGutVeilMeander1.o" "MaterialGutVeilMeander.i1[1]";
connectAttr "MaterialGutVeilSpineCurve.ocr" "MaterialGutVeilMeander0.i1";
connectAttr "MaterialGutVeilLobularShape.ocr" "MaterialGutVeilMeander1.i1";
connectAttr "MaterialGutVeilMidline0.o" "MaterialGutVeilMidline.i1[0]";
connectAttr "MaterialGutVeilMidline1.o" "MaterialGutVeilMidline.i1[1]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilMidline0.i1";
connectAttr "MaterialGutVeilMeander.o1" "MaterialGutVeilMidline1.i1";
connectAttr "MaterialGutVeilFromMain0.o" "MaterialGutVeilFromMain.i1[0]";
connectAttr "MaterialGutVeilFromMain1.o" "MaterialGutVeilFromMain.i1[1]";
connectAttr "MaterialGutVeilLength.ocr" "MaterialGutVeilFromMain0.i1";
connectAttr "MaterialGutVeilMidline.o1" "MaterialGutVeilFromMain1.i1";
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilCentralLimit.ipr";
connectAttr "MaterialGutVeilCentralLimit.opr" "MaterialGutVeilCentral.v";
connectAttr "MaterialGutVeilOffshoot0At0.o" "MaterialGutVeilOffshoot0At.i1[0]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilOffshoot0At0.i1";
connectAttr "MaterialGutVeilOffshoot0At.o1" "MaterialGutVeilOffshoot0Fan.i1";
connectAttr "MaterialGutVeilOffshoot0At.o1" "MaterialGutVeilOffshoot0Fan.i2";
connectAttr "MaterialGutVeilOffshoot0Delta0.o" "MaterialGutVeilOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot0Delta1.o" "MaterialGutVeilOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot0At.o1" "MaterialGutVeilOffshoot0Delta0.i1";
connectAttr "MaterialGutVeilOffshoot0Fan.o" "MaterialGutVeilOffshoot0Delta1.i1";
connectAttr "MaterialGutVeilOffshoot0Tangent0.o" "MaterialGutVeilOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot0At.o1" "MaterialGutVeilOffshoot0Tangent0.i1"
		;
connectAttr "MaterialGutVeilOffshoot0Across0.o" "MaterialGutVeilOffshoot0Across.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot0Across1.o" "MaterialGutVeilOffshoot0Across.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot0Across2.o" "MaterialGutVeilOffshoot0Across.i1[2]"
		;
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilOffshoot0Across0.i1";
connectAttr "MaterialGutVeilOffshoot0Delta.o1" "MaterialGutVeilOffshoot0Across1.i1"
		;
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilOffshoot0Across2.i1";
connectAttr "MaterialGutVeilOffshoot0Across.o1" "MaterialGutVeilOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot0TipLimit.opr" "MaterialGutVeilOffshoot0Tip.v"
		;
connectAttr "MaterialGutVeilOffshoot0Tangent.o1" "MaterialGutVeilOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot0EndLimit.opr" "MaterialGutVeilOffshoot0End.v"
		;
connectAttr "MaterialGutVeilOffshoot0Tip.ocr" "MaterialGutVeilOffshoot0Reach.i1"
		;
connectAttr "MaterialGutVeilOffshoot0End.ocr" "MaterialGutVeilOffshoot0Reach.i2"
		;
connectAttr "MaterialGutVeilOffshoot1At0.o" "MaterialGutVeilOffshoot1At.i1[0]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilOffshoot1At0.i1";
connectAttr "MaterialGutVeilOffshoot1At.o1" "MaterialGutVeilOffshoot1Fan.i1";
connectAttr "MaterialGutVeilOffshoot1At.o1" "MaterialGutVeilOffshoot1Fan.i2";
connectAttr "MaterialGutVeilOffshoot1Delta0.o" "MaterialGutVeilOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot1Delta1.o" "MaterialGutVeilOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot1At.o1" "MaterialGutVeilOffshoot1Delta0.i1";
connectAttr "MaterialGutVeilOffshoot1Fan.o" "MaterialGutVeilOffshoot1Delta1.i1";
connectAttr "MaterialGutVeilOffshoot1Tangent0.o" "MaterialGutVeilOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot1At.o1" "MaterialGutVeilOffshoot1Tangent0.i1"
		;
connectAttr "MaterialGutVeilOffshoot1Across0.o" "MaterialGutVeilOffshoot1Across.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot1Across1.o" "MaterialGutVeilOffshoot1Across.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot1Across2.o" "MaterialGutVeilOffshoot1Across.i1[2]"
		;
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilOffshoot1Across0.i1";
connectAttr "MaterialGutVeilOffshoot1Delta.o1" "MaterialGutVeilOffshoot1Across1.i1"
		;
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilOffshoot1Across2.i1";
connectAttr "MaterialGutVeilOffshoot1Across.o1" "MaterialGutVeilOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot1TipLimit.opr" "MaterialGutVeilOffshoot1Tip.v"
		;
connectAttr "MaterialGutVeilOffshoot1Tangent.o1" "MaterialGutVeilOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot1EndLimit.opr" "MaterialGutVeilOffshoot1End.v"
		;
connectAttr "MaterialGutVeilOffshoot1Tip.ocr" "MaterialGutVeilOffshoot1Reach.i1"
		;
connectAttr "MaterialGutVeilOffshoot1End.ocr" "MaterialGutVeilOffshoot1Reach.i2"
		;
connectAttr "MaterialGutVeilOffshoot2At0.o" "MaterialGutVeilOffshoot2At.i1[0]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilOffshoot2At0.i1";
connectAttr "MaterialGutVeilOffshoot2At.o1" "MaterialGutVeilOffshoot2Fan.i1";
connectAttr "MaterialGutVeilOffshoot2At.o1" "MaterialGutVeilOffshoot2Fan.i2";
connectAttr "MaterialGutVeilOffshoot2Delta0.o" "MaterialGutVeilOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot2Delta1.o" "MaterialGutVeilOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot2At.o1" "MaterialGutVeilOffshoot2Delta0.i1";
connectAttr "MaterialGutVeilOffshoot2Fan.o" "MaterialGutVeilOffshoot2Delta1.i1";
connectAttr "MaterialGutVeilOffshoot2Tangent0.o" "MaterialGutVeilOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot2At.o1" "MaterialGutVeilOffshoot2Tangent0.i1"
		;
connectAttr "MaterialGutVeilOffshoot2Across0.o" "MaterialGutVeilOffshoot2Across.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot2Across1.o" "MaterialGutVeilOffshoot2Across.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot2Across2.o" "MaterialGutVeilOffshoot2Across.i1[2]"
		;
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilOffshoot2Across0.i1";
connectAttr "MaterialGutVeilOffshoot2Delta.o1" "MaterialGutVeilOffshoot2Across1.i1"
		;
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilOffshoot2Across2.i1";
connectAttr "MaterialGutVeilOffshoot2Across.o1" "MaterialGutVeilOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot2TipLimit.opr" "MaterialGutVeilOffshoot2Tip.v"
		;
connectAttr "MaterialGutVeilOffshoot2Tangent.o1" "MaterialGutVeilOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot2EndLimit.opr" "MaterialGutVeilOffshoot2End.v"
		;
connectAttr "MaterialGutVeilOffshoot2Tip.ocr" "MaterialGutVeilOffshoot2Reach.i1"
		;
connectAttr "MaterialGutVeilOffshoot2End.ocr" "MaterialGutVeilOffshoot2Reach.i2"
		;
connectAttr "MaterialGutVeilOffshoot3At0.o" "MaterialGutVeilOffshoot3At.i1[0]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilOffshoot3At0.i1";
connectAttr "MaterialGutVeilOffshoot3At.o1" "MaterialGutVeilOffshoot3Fan.i1";
connectAttr "MaterialGutVeilOffshoot3At.o1" "MaterialGutVeilOffshoot3Fan.i2";
connectAttr "MaterialGutVeilOffshoot3Delta0.o" "MaterialGutVeilOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot3Delta1.o" "MaterialGutVeilOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot3At.o1" "MaterialGutVeilOffshoot3Delta0.i1";
connectAttr "MaterialGutVeilOffshoot3Fan.o" "MaterialGutVeilOffshoot3Delta1.i1";
connectAttr "MaterialGutVeilOffshoot3Tangent0.o" "MaterialGutVeilOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot3At.o1" "MaterialGutVeilOffshoot3Tangent0.i1"
		;
connectAttr "MaterialGutVeilOffshoot3Across0.o" "MaterialGutVeilOffshoot3Across.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot3Across1.o" "MaterialGutVeilOffshoot3Across.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot3Across2.o" "MaterialGutVeilOffshoot3Across.i1[2]"
		;
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilOffshoot3Across0.i1";
connectAttr "MaterialGutVeilOffshoot3Delta.o1" "MaterialGutVeilOffshoot3Across1.i1"
		;
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilOffshoot3Across2.i1";
connectAttr "MaterialGutVeilOffshoot3Across.o1" "MaterialGutVeilOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot3TipLimit.opr" "MaterialGutVeilOffshoot3Tip.v"
		;
connectAttr "MaterialGutVeilOffshoot3Tangent.o1" "MaterialGutVeilOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot3EndLimit.opr" "MaterialGutVeilOffshoot3End.v"
		;
connectAttr "MaterialGutVeilOffshoot3Tip.ocr" "MaterialGutVeilOffshoot3Reach.i1"
		;
connectAttr "MaterialGutVeilOffshoot3End.ocr" "MaterialGutVeilOffshoot3Reach.i2"
		;
connectAttr "MaterialGutVeilOffshoot4At0.o" "MaterialGutVeilOffshoot4At.i1[0]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilOffshoot4At0.i1";
connectAttr "MaterialGutVeilOffshoot4At.o1" "MaterialGutVeilOffshoot4Fan.i1";
connectAttr "MaterialGutVeilOffshoot4At.o1" "MaterialGutVeilOffshoot4Fan.i2";
connectAttr "MaterialGutVeilOffshoot4Delta0.o" "MaterialGutVeilOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot4Delta1.o" "MaterialGutVeilOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot4At.o1" "MaterialGutVeilOffshoot4Delta0.i1";
connectAttr "MaterialGutVeilOffshoot4Fan.o" "MaterialGutVeilOffshoot4Delta1.i1";
connectAttr "MaterialGutVeilOffshoot4Tangent0.o" "MaterialGutVeilOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot4At.o1" "MaterialGutVeilOffshoot4Tangent0.i1"
		;
connectAttr "MaterialGutVeilOffshoot4Across0.o" "MaterialGutVeilOffshoot4Across.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot4Across1.o" "MaterialGutVeilOffshoot4Across.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot4Across2.o" "MaterialGutVeilOffshoot4Across.i1[2]"
		;
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilOffshoot4Across0.i1";
connectAttr "MaterialGutVeilOffshoot4Delta.o1" "MaterialGutVeilOffshoot4Across1.i1"
		;
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilOffshoot4Across2.i1";
connectAttr "MaterialGutVeilOffshoot4Across.o1" "MaterialGutVeilOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot4TipLimit.opr" "MaterialGutVeilOffshoot4Tip.v"
		;
connectAttr "MaterialGutVeilOffshoot4Tangent.o1" "MaterialGutVeilOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot4EndLimit.opr" "MaterialGutVeilOffshoot4End.v"
		;
connectAttr "MaterialGutVeilOffshoot4Tip.ocr" "MaterialGutVeilOffshoot4Reach.i1"
		;
connectAttr "MaterialGutVeilOffshoot4End.ocr" "MaterialGutVeilOffshoot4Reach.i2"
		;
connectAttr "MaterialGutVeilOffshoot5At0.o" "MaterialGutVeilOffshoot5At.i1[0]";
connectAttr "MaterialGutVeilBreadth.ocr" "MaterialGutVeilOffshoot5At0.i1";
connectAttr "MaterialGutVeilOffshoot5At.o1" "MaterialGutVeilOffshoot5Fan.i1";
connectAttr "MaterialGutVeilOffshoot5At.o1" "MaterialGutVeilOffshoot5Fan.i2";
connectAttr "MaterialGutVeilOffshoot5Delta0.o" "MaterialGutVeilOffshoot5Delta.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot5Delta1.o" "MaterialGutVeilOffshoot5Delta.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot5At.o1" "MaterialGutVeilOffshoot5Delta0.i1";
connectAttr "MaterialGutVeilOffshoot5Fan.o" "MaterialGutVeilOffshoot5Delta1.i1";
connectAttr "MaterialGutVeilOffshoot5Tangent0.o" "MaterialGutVeilOffshoot5Tangent.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot5At.o1" "MaterialGutVeilOffshoot5Tangent0.i1"
		;
connectAttr "MaterialGutVeilOffshoot5Across0.o" "MaterialGutVeilOffshoot5Across.i1[0]"
		;
connectAttr "MaterialGutVeilOffshoot5Across1.o" "MaterialGutVeilOffshoot5Across.i1[1]"
		;
connectAttr "MaterialGutVeilOffshoot5Across2.o" "MaterialGutVeilOffshoot5Across.i1[2]"
		;
connectAttr "MaterialGutVeilFromMain.o1" "MaterialGutVeilOffshoot5Across0.i1";
connectAttr "MaterialGutVeilOffshoot5Delta.o1" "MaterialGutVeilOffshoot5Across1.i1"
		;
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilOffshoot5Across2.i1";
connectAttr "MaterialGutVeilOffshoot5Across.o1" "MaterialGutVeilOffshoot5TipLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot5TipLimit.opr" "MaterialGutVeilOffshoot5Tip.v"
		;
connectAttr "MaterialGutVeilOffshoot5Tangent.o1" "MaterialGutVeilOffshoot5EndLimit.ipr"
		;
connectAttr "MaterialGutVeilOffshoot5EndLimit.opr" "MaterialGutVeilOffshoot5End.v"
		;
connectAttr "MaterialGutVeilOffshoot5Tip.ocr" "MaterialGutVeilOffshoot5Reach.i1"
		;
connectAttr "MaterialGutVeilOffshoot5End.ocr" "MaterialGutVeilOffshoot5Reach.i2"
		;
connectAttr "MaterialGutVeilOffshoot0Reach.o" "MaterialGutVeilFork.i[0]";
connectAttr "MaterialGutVeilOffshoot1Reach.o" "MaterialGutVeilFork.i[1]";
connectAttr "MaterialGutVeilOffshoot2Reach.o" "MaterialGutVeilFork.i[2]";
connectAttr "MaterialGutVeilOffshoot3Reach.o" "MaterialGutVeilFork.i[3]";
connectAttr "MaterialGutVeilOffshoot4Reach.o" "MaterialGutVeilFork.i[4]";
connectAttr "MaterialGutVeilOffshoot5Reach.o" "MaterialGutVeilFork.i[5]";
connectAttr "MaterialGutVeilCentral.ocr" "MaterialGutVeilTree.i[0]";
connectAttr "MaterialGutVeilFork.o" "MaterialGutVeilTree.i[1]";
connectAttr "MaterialGutVeilMembraneMatrix.o" "MaterialGutVeilMembrane.uv";
connectAttr "MaterialGutVeilMembraneMatrix.ofs" "MaterialGutVeilMembrane.fs";
connectAttr "MaterialGutVeilThreads0.o" "MaterialGutVeilThreads.i1[0]";
connectAttr "MaterialGutVeilThreads1.o" "MaterialGutVeilThreads.i1[1]";
connectAttr "MaterialGutVeilMembrane.ocr" "MaterialGutVeilThreads0.i1";
connectAttr "MaterialGutVeilSurface.ocr" "MaterialGutVeilThreads1.i1";
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilAdherentLimit.ipr";
connectAttr "MaterialGutVeilAdherentLimit.opr" "MaterialGutVeilAdherent.v";
connectAttr "MaterialGutVeilAdherent.ocr" "MaterialGutVeilIslands.i1";
connectAttr "MaterialGutVeilLobularShape.ocr" "MaterialGutVeilIslands.i2";
connectAttr "MaterialGutVeilVeil0.o" "MaterialGutVeilVeil.i1[0]";
connectAttr "MaterialGutVeilVeil1.o" "MaterialGutVeilVeil.i1[1]";
connectAttr "MaterialGutVeilVeil2.o" "MaterialGutVeilVeil.i1[2]";
connectAttr "MaterialGutVeilVeil3.o" "MaterialGutVeilVeil.i1[3]";
connectAttr "MaterialGutVeilVeil4.o" "MaterialGutVeilVeil.i1[4]";
connectAttr "MaterialGutVeilLobularShape.ocr" "MaterialGutVeilVeil0.i1";
connectAttr "MaterialGutVeilTree.o" "MaterialGutVeilVeil1.i1";
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilVeil2.i1";
connectAttr "MaterialGutVeilThreads.o1" "MaterialGutVeilVeil3.i1";
connectAttr "MaterialGutVeilIslands.o" "MaterialGutVeilVeil4.i1";
connectAttr "MaterialGutVeilAbove0.o" "MaterialGutVeilAbove.i1[0]";
connectAttr "MaterialGutVeilAbove1.o" "MaterialGutVeilAbove.i1[1]";
connectAttr "MaterialGutVeilAbove2.o" "MaterialGutVeilAbove.i1[2]";
connectAttr "MaterialGutVeilAbove3.o" "MaterialGutVeilAbove.i1[3]";
connectAttr "MaterialGutVeilAbove4.o" "MaterialGutVeilAbove.i1[4]";
connectAttr "MaterialGutVeilAbove5.o" "MaterialGutVeilAbove.i1[5]";
connectAttr "MaterialGutVeilLobularShape.ocr" "MaterialGutVeilAbove0.i1";
connectAttr "MaterialGutVeilThreads.o1" "MaterialGutVeilAbove1.i1";
connectAttr "MaterialGutVeilCentral.ocr" "MaterialGutVeilAbove2.i1";
connectAttr "MaterialGutVeilFork.o" "MaterialGutVeilAbove3.i1";
connectAttr "MaterialGutVeilIslands.o" "MaterialGutVeilAbove4.i1";
connectAttr "MaterialGutVeilFlank.ocr" "MaterialGutVeilAbove5.i1";
connectAttr "MaterialGutVeilWetness0.o" "MaterialGutVeilWetness.i1[0]";
connectAttr "MaterialGutVeilWetness1.o" "MaterialGutVeilWetness.i1[1]";
connectAttr "MaterialGutVeilWetness2.o" "MaterialGutVeilWetness.i1[2]";
connectAttr "MaterialGutVeilWetness3.o" "MaterialGutVeilWetness.i1[3]";
connectAttr "MaterialGutVeilWetness4.o" "MaterialGutVeilWetness.i1[4]";
connectAttr "MaterialGutVeilLobularShape.ocr" "MaterialGutVeilWetness0.i1";
connectAttr "MaterialGutVeilIslets.ocr" "MaterialGutVeilWetness1.i1";
connectAttr "MaterialGutVeilThreads.o1" "MaterialGutVeilWetness2.i1";
connectAttr "MaterialGutVeilTree.o" "MaterialGutVeilWetness3.i1";
connectAttr "MaterialGutVeilAdherent.ocr" "MaterialGutVeilWetness4.i1";
connectAttr "MaterialGutVeilVeil.o1" "MaterialGutVeilColourInputLimit.ipr";
connectAttr "MaterialGutVeilAbove.o1" "MaterialGutVeilReliefInputLimit.ipr";
connectAttr "MaterialGutVeilWetness.o1" "MaterialGutVeilFinishInputLimit.ipr";
connectAttr "MaterialGutVeilColourInputLimit.opr" "MaterialGutVeilBody.v";
connectAttr "MaterialGutVeilFinishInputLimit.opr" "MaterialGutVeilFinish.v";
connectAttr "MaterialGutVeilReliefInputLimit.opr" "MaterialGutVeilFieldSection.v"
		;
connectAttr "MaterialGutVeilBody.oc" "MaterialGutVeil.base_color";
connectAttr "MaterialGutVeilFinish.ocr" "MaterialGutVeil.specular_roughness";
connectAttr "MaterialGutVeilImpression.o" "MaterialGutVeil.n";
connectAttr "MaterialGutVeilBody.oc" "MaterialGutVeil.subsurface_color";
connectAttr "MaterialGutVeilBody.oc" "MaterialGutVeil.transmission_color";
connectAttr "MaterialGutVeilFieldSection.ocr" "MaterialGutVeilImpression.bv";
connectAttr "MaterialGutVeil.out" "MaterialGutVeilCasting.ss";
connectAttr "MaterialGutVeilCouponShape.iog" "MaterialGutVeilCasting.dsm" -na;
connectAttr "MaterialGutVeilCasting.msg" "materialInfo1.sg";
connectAttr "polyCube1.out" "polyBevel1.ip";
connectAttr "MaterialGutVeilCouponShape.wm" "polyBevel1.mp";
connectAttr "MaterialGutVeilFieldSection.ocr" "MaterialGutVeilRead.i1x";
connectAttr "MaterialGutVeilFinish.ocr" "MaterialGutVeilRead.i1y";
connectAttr "MaterialGutBeadsBreadthFrame.o" "MaterialGutBeadsBreadth.uv";
connectAttr "MaterialGutBeadsBreadthFrame.ofs" "MaterialGutBeadsBreadth.fs";
connectAttr "MaterialGutBeadsLengthFrame.o" "MaterialGutBeadsLength.uv";
connectAttr "MaterialGutBeadsLengthFrame.ofs" "MaterialGutBeadsLength.fs";
connectAttr "MaterialGutBeadsLobularShapeMatrix.o" "MaterialGutBeadsLobularShape.uv"
		;
connectAttr "MaterialGutBeadsLobularShapeMatrix.ofs" "MaterialGutBeadsLobularShape.fs"
		;
connectAttr "MaterialGutBeadsFlankMatrix.o" "MaterialGutBeadsFlank.uv";
connectAttr "MaterialGutBeadsFlankMatrix.ofs" "MaterialGutBeadsFlank.fs";
connectAttr "MaterialGutBeadsIsletsMatrix.o" "MaterialGutBeadsIslets.uv";
connectAttr "MaterialGutBeadsIsletsMatrix.ofs" "MaterialGutBeadsIslets.fs";
connectAttr "MaterialGutBeadsSurfaceMatrix.o" "MaterialGutBeadsSurface.uv";
connectAttr "MaterialGutBeadsSurfaceMatrix.ofs" "MaterialGutBeadsSurface.fs";
connectAttr "MaterialGutBeadsLength.ocr" "MaterialGutBeadsSpineCurveLimit.ipr";
connectAttr "MaterialGutBeadsSpineCurveLimit.opr" "MaterialGutBeadsSpineCurve.v"
		;
connectAttr "MaterialGutBeadsMeander0.o" "MaterialGutBeadsMeander.i1[0]";
connectAttr "MaterialGutBeadsMeander1.o" "MaterialGutBeadsMeander.i1[1]";
connectAttr "MaterialGutBeadsSpineCurve.ocr" "MaterialGutBeadsMeander0.i1";
connectAttr "MaterialGutBeadsLobularShape.ocr" "MaterialGutBeadsMeander1.i1";
connectAttr "MaterialGutBeadsMidline0.o" "MaterialGutBeadsMidline.i1[0]";
connectAttr "MaterialGutBeadsMidline1.o" "MaterialGutBeadsMidline.i1[1]";
connectAttr "MaterialGutBeadsLength.ocr" "MaterialGutBeadsMidline0.i1";
connectAttr "MaterialGutBeadsMeander.o1" "MaterialGutBeadsMidline1.i1";
connectAttr "MaterialGutBeadsFromMain0.o" "MaterialGutBeadsFromMain.i1[0]";
connectAttr "MaterialGutBeadsFromMain1.o" "MaterialGutBeadsFromMain.i1[1]";
connectAttr "MaterialGutBeadsBreadth.ocr" "MaterialGutBeadsFromMain0.i1";
connectAttr "MaterialGutBeadsMidline.o1" "MaterialGutBeadsFromMain1.i1";
connectAttr "MaterialGutBeadsFromMain.o1" "MaterialGutBeadsCentralLimit.ipr";
connectAttr "MaterialGutBeadsCentralLimit.opr" "MaterialGutBeadsCentral.v";
connectAttr "MaterialGutBeadsOffshoot0At0.o" "MaterialGutBeadsOffshoot0At.i1[0]"
		;
connectAttr "MaterialGutBeadsLength.ocr" "MaterialGutBeadsOffshoot0At0.i1";
connectAttr "MaterialGutBeadsOffshoot0At.o1" "MaterialGutBeadsOffshoot0Fan.i1";
connectAttr "MaterialGutBeadsOffshoot0At.o1" "MaterialGutBeadsOffshoot0Fan.i2";
connectAttr "MaterialGutBeadsOffshoot0Delta0.o" "MaterialGutBeadsOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot0Delta1.o" "MaterialGutBeadsOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot0At.o1" "MaterialGutBeadsOffshoot0Delta0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot0Fan.o" "MaterialGutBeadsOffshoot0Delta1.i1"
		;
connectAttr "MaterialGutBeadsOffshoot0Tangent0.o" "MaterialGutBeadsOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot0At.o1" "MaterialGutBeadsOffshoot0Tangent0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot0Across0.o" "MaterialGutBeadsOffshoot0Across.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot0Across1.o" "MaterialGutBeadsOffshoot0Across.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot0Across2.o" "MaterialGutBeadsOffshoot0Across.i1[2]"
		;
connectAttr "MaterialGutBeadsFromMain.o1" "MaterialGutBeadsOffshoot0Across0.i1";
connectAttr "MaterialGutBeadsOffshoot0Delta.o1" "MaterialGutBeadsOffshoot0Across1.i1"
		;
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsOffshoot0Across2.i1";
connectAttr "MaterialGutBeadsOffshoot0Across.o1" "MaterialGutBeadsOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot0TipLimit.opr" "MaterialGutBeadsOffshoot0Tip.v"
		;
connectAttr "MaterialGutBeadsOffshoot0Tangent.o1" "MaterialGutBeadsOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot0EndLimit.opr" "MaterialGutBeadsOffshoot0End.v"
		;
connectAttr "MaterialGutBeadsOffshoot0Tip.ocr" "MaterialGutBeadsOffshoot0Reach.i1"
		;
connectAttr "MaterialGutBeadsOffshoot0End.ocr" "MaterialGutBeadsOffshoot0Reach.i2"
		;
connectAttr "MaterialGutBeadsOffshoot1At0.o" "MaterialGutBeadsOffshoot1At.i1[0]"
		;
connectAttr "MaterialGutBeadsLength.ocr" "MaterialGutBeadsOffshoot1At0.i1";
connectAttr "MaterialGutBeadsOffshoot1At.o1" "MaterialGutBeadsOffshoot1Fan.i1";
connectAttr "MaterialGutBeadsOffshoot1At.o1" "MaterialGutBeadsOffshoot1Fan.i2";
connectAttr "MaterialGutBeadsOffshoot1Delta0.o" "MaterialGutBeadsOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot1Delta1.o" "MaterialGutBeadsOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot1At.o1" "MaterialGutBeadsOffshoot1Delta0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot1Fan.o" "MaterialGutBeadsOffshoot1Delta1.i1"
		;
connectAttr "MaterialGutBeadsOffshoot1Tangent0.o" "MaterialGutBeadsOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot1At.o1" "MaterialGutBeadsOffshoot1Tangent0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot1Across0.o" "MaterialGutBeadsOffshoot1Across.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot1Across1.o" "MaterialGutBeadsOffshoot1Across.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot1Across2.o" "MaterialGutBeadsOffshoot1Across.i1[2]"
		;
connectAttr "MaterialGutBeadsFromMain.o1" "MaterialGutBeadsOffshoot1Across0.i1";
connectAttr "MaterialGutBeadsOffshoot1Delta.o1" "MaterialGutBeadsOffshoot1Across1.i1"
		;
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsOffshoot1Across2.i1";
connectAttr "MaterialGutBeadsOffshoot1Across.o1" "MaterialGutBeadsOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot1TipLimit.opr" "MaterialGutBeadsOffshoot1Tip.v"
		;
connectAttr "MaterialGutBeadsOffshoot1Tangent.o1" "MaterialGutBeadsOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot1EndLimit.opr" "MaterialGutBeadsOffshoot1End.v"
		;
connectAttr "MaterialGutBeadsOffshoot1Tip.ocr" "MaterialGutBeadsOffshoot1Reach.i1"
		;
connectAttr "MaterialGutBeadsOffshoot1End.ocr" "MaterialGutBeadsOffshoot1Reach.i2"
		;
connectAttr "MaterialGutBeadsOffshoot2At0.o" "MaterialGutBeadsOffshoot2At.i1[0]"
		;
connectAttr "MaterialGutBeadsLength.ocr" "MaterialGutBeadsOffshoot2At0.i1";
connectAttr "MaterialGutBeadsOffshoot2At.o1" "MaterialGutBeadsOffshoot2Fan.i1";
connectAttr "MaterialGutBeadsOffshoot2At.o1" "MaterialGutBeadsOffshoot2Fan.i2";
connectAttr "MaterialGutBeadsOffshoot2Delta0.o" "MaterialGutBeadsOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot2Delta1.o" "MaterialGutBeadsOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot2At.o1" "MaterialGutBeadsOffshoot2Delta0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot2Fan.o" "MaterialGutBeadsOffshoot2Delta1.i1"
		;
connectAttr "MaterialGutBeadsOffshoot2Tangent0.o" "MaterialGutBeadsOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot2At.o1" "MaterialGutBeadsOffshoot2Tangent0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot2Across0.o" "MaterialGutBeadsOffshoot2Across.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot2Across1.o" "MaterialGutBeadsOffshoot2Across.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot2Across2.o" "MaterialGutBeadsOffshoot2Across.i1[2]"
		;
connectAttr "MaterialGutBeadsFromMain.o1" "MaterialGutBeadsOffshoot2Across0.i1";
connectAttr "MaterialGutBeadsOffshoot2Delta.o1" "MaterialGutBeadsOffshoot2Across1.i1"
		;
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsOffshoot2Across2.i1";
connectAttr "MaterialGutBeadsOffshoot2Across.o1" "MaterialGutBeadsOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot2TipLimit.opr" "MaterialGutBeadsOffshoot2Tip.v"
		;
connectAttr "MaterialGutBeadsOffshoot2Tangent.o1" "MaterialGutBeadsOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot2EndLimit.opr" "MaterialGutBeadsOffshoot2End.v"
		;
connectAttr "MaterialGutBeadsOffshoot2Tip.ocr" "MaterialGutBeadsOffshoot2Reach.i1"
		;
connectAttr "MaterialGutBeadsOffshoot2End.ocr" "MaterialGutBeadsOffshoot2Reach.i2"
		;
connectAttr "MaterialGutBeadsOffshoot3At0.o" "MaterialGutBeadsOffshoot3At.i1[0]"
		;
connectAttr "MaterialGutBeadsLength.ocr" "MaterialGutBeadsOffshoot3At0.i1";
connectAttr "MaterialGutBeadsOffshoot3At.o1" "MaterialGutBeadsOffshoot3Fan.i1";
connectAttr "MaterialGutBeadsOffshoot3At.o1" "MaterialGutBeadsOffshoot3Fan.i2";
connectAttr "MaterialGutBeadsOffshoot3Delta0.o" "MaterialGutBeadsOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot3Delta1.o" "MaterialGutBeadsOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot3At.o1" "MaterialGutBeadsOffshoot3Delta0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot3Fan.o" "MaterialGutBeadsOffshoot3Delta1.i1"
		;
connectAttr "MaterialGutBeadsOffshoot3Tangent0.o" "MaterialGutBeadsOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot3At.o1" "MaterialGutBeadsOffshoot3Tangent0.i1"
		;
connectAttr "MaterialGutBeadsOffshoot3Across0.o" "MaterialGutBeadsOffshoot3Across.i1[0]"
		;
connectAttr "MaterialGutBeadsOffshoot3Across1.o" "MaterialGutBeadsOffshoot3Across.i1[1]"
		;
connectAttr "MaterialGutBeadsOffshoot3Across2.o" "MaterialGutBeadsOffshoot3Across.i1[2]"
		;
connectAttr "MaterialGutBeadsFromMain.o1" "MaterialGutBeadsOffshoot3Across0.i1";
connectAttr "MaterialGutBeadsOffshoot3Delta.o1" "MaterialGutBeadsOffshoot3Across1.i1"
		;
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsOffshoot3Across2.i1";
connectAttr "MaterialGutBeadsOffshoot3Across.o1" "MaterialGutBeadsOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot3TipLimit.opr" "MaterialGutBeadsOffshoot3Tip.v"
		;
connectAttr "MaterialGutBeadsOffshoot3Tangent.o1" "MaterialGutBeadsOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialGutBeadsOffshoot3EndLimit.opr" "MaterialGutBeadsOffshoot3End.v"
		;
connectAttr "MaterialGutBeadsOffshoot3Tip.ocr" "MaterialGutBeadsOffshoot3Reach.i1"
		;
connectAttr "MaterialGutBeadsOffshoot3End.ocr" "MaterialGutBeadsOffshoot3Reach.i2"
		;
connectAttr "MaterialGutBeadsOffshoot0Reach.o" "MaterialGutBeadsFork.i[0]";
connectAttr "MaterialGutBeadsOffshoot1Reach.o" "MaterialGutBeadsFork.i[1]";
connectAttr "MaterialGutBeadsOffshoot2Reach.o" "MaterialGutBeadsFork.i[2]";
connectAttr "MaterialGutBeadsOffshoot3Reach.o" "MaterialGutBeadsFork.i[3]";
connectAttr "MaterialGutBeadsCentral.ocr" "MaterialGutBeadsTree.i[0]";
connectAttr "MaterialGutBeadsFork.o" "MaterialGutBeadsTree.i[1]";
connectAttr "MaterialGutBeadsMembraneMatrix.o" "MaterialGutBeadsMembrane.uv";
connectAttr "MaterialGutBeadsMembraneMatrix.ofs" "MaterialGutBeadsMembrane.fs";
connectAttr "MaterialGutBeadsThreads0.o" "MaterialGutBeadsThreads.i1[0]";
connectAttr "MaterialGutBeadsThreads1.o" "MaterialGutBeadsThreads.i1[1]";
connectAttr "MaterialGutBeadsMembrane.ocr" "MaterialGutBeadsThreads0.i1";
connectAttr "MaterialGutBeadsSurface.ocr" "MaterialGutBeadsThreads1.i1";
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsAdherentLimit.ipr";
connectAttr "MaterialGutBeadsAdherentLimit.opr" "MaterialGutBeadsAdherent.v";
connectAttr "MaterialGutBeadsAdherent.ocr" "MaterialGutBeadsIslands.i1";
connectAttr "MaterialGutBeadsLobularShape.ocr" "MaterialGutBeadsIslands.i2";
connectAttr "MaterialGutBeadsVeil0.o" "MaterialGutBeadsVeil.i1[0]";
connectAttr "MaterialGutBeadsVeil1.o" "MaterialGutBeadsVeil.i1[1]";
connectAttr "MaterialGutBeadsVeil2.o" "MaterialGutBeadsVeil.i1[2]";
connectAttr "MaterialGutBeadsVeil3.o" "MaterialGutBeadsVeil.i1[3]";
connectAttr "MaterialGutBeadsVeil4.o" "MaterialGutBeadsVeil.i1[4]";
connectAttr "MaterialGutBeadsLobularShape.ocr" "MaterialGutBeadsVeil0.i1";
connectAttr "MaterialGutBeadsTree.o" "MaterialGutBeadsVeil1.i1";
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsVeil2.i1";
connectAttr "MaterialGutBeadsThreads.o1" "MaterialGutBeadsVeil3.i1";
connectAttr "MaterialGutBeadsIslands.o" "MaterialGutBeadsVeil4.i1";
connectAttr "MaterialGutBeadsAbove0.o" "MaterialGutBeadsAbove.i1[0]";
connectAttr "MaterialGutBeadsAbove1.o" "MaterialGutBeadsAbove.i1[1]";
connectAttr "MaterialGutBeadsAbove2.o" "MaterialGutBeadsAbove.i1[2]";
connectAttr "MaterialGutBeadsAbove3.o" "MaterialGutBeadsAbove.i1[3]";
connectAttr "MaterialGutBeadsAbove4.o" "MaterialGutBeadsAbove.i1[4]";
connectAttr "MaterialGutBeadsAbove5.o" "MaterialGutBeadsAbove.i1[5]";
connectAttr "MaterialGutBeadsLobularShape.ocr" "MaterialGutBeadsAbove0.i1";
connectAttr "MaterialGutBeadsThreads.o1" "MaterialGutBeadsAbove1.i1";
connectAttr "MaterialGutBeadsCentral.ocr" "MaterialGutBeadsAbove2.i1";
connectAttr "MaterialGutBeadsFork.o" "MaterialGutBeadsAbove3.i1";
connectAttr "MaterialGutBeadsIslands.o" "MaterialGutBeadsAbove4.i1";
connectAttr "MaterialGutBeadsFlank.ocr" "MaterialGutBeadsAbove5.i1";
connectAttr "MaterialGutBeadsWetness0.o" "MaterialGutBeadsWetness.i1[0]";
connectAttr "MaterialGutBeadsWetness1.o" "MaterialGutBeadsWetness.i1[1]";
connectAttr "MaterialGutBeadsWetness2.o" "MaterialGutBeadsWetness.i1[2]";
connectAttr "MaterialGutBeadsWetness3.o" "MaterialGutBeadsWetness.i1[3]";
connectAttr "MaterialGutBeadsWetness4.o" "MaterialGutBeadsWetness.i1[4]";
connectAttr "MaterialGutBeadsLobularShape.ocr" "MaterialGutBeadsWetness0.i1";
connectAttr "MaterialGutBeadsIslets.ocr" "MaterialGutBeadsWetness1.i1";
connectAttr "MaterialGutBeadsThreads.o1" "MaterialGutBeadsWetness2.i1";
connectAttr "MaterialGutBeadsTree.o" "MaterialGutBeadsWetness3.i1";
connectAttr "MaterialGutBeadsAdherent.ocr" "MaterialGutBeadsWetness4.i1";
connectAttr "MaterialGutBeadsVeil.o1" "MaterialGutBeadsColourInputLimit.ipr";
connectAttr "MaterialGutBeadsAbove.o1" "MaterialGutBeadsReliefInputLimit.ipr";
connectAttr "MaterialGutBeadsWetness.o1" "MaterialGutBeadsFinishInputLimit.ipr";
connectAttr "MaterialGutBeadsColourInputLimit.opr" "MaterialGutBeadsBody.v";
connectAttr "MaterialGutBeadsFinishInputLimit.opr" "MaterialGutBeadsFinish.v";
connectAttr "MaterialGutBeadsReliefInputLimit.opr" "MaterialGutBeadsFieldSection.v"
		;
connectAttr "MaterialGutBeadsBody.oc" "MaterialGutBeads.base_color";
connectAttr "MaterialGutBeadsFinish.ocr" "MaterialGutBeads.specular_roughness";
connectAttr "MaterialGutBeadsImpression.o" "MaterialGutBeads.n";
connectAttr "MaterialGutBeadsBody.oc" "MaterialGutBeads.subsurface_color";
connectAttr "MaterialGutBeadsFieldSection.ocr" "MaterialGutBeadsImpression.bv";
connectAttr "MaterialGutBeads.out" "MaterialGutBeadsCasting.ss";
connectAttr "MaterialGutBeadsCouponShape.iog" "MaterialGutBeadsCasting.dsm" -na;
connectAttr "MaterialGutBeadsCasting.msg" "materialInfo2.sg";
connectAttr "polyCube2.out" "polyBevel2.ip";
connectAttr "MaterialGutBeadsCouponShape.wm" "polyBevel2.mp";
connectAttr "MaterialGutBeadsFieldSection.ocr" "MaterialGutBeadsRead.i1x";
connectAttr "MaterialGutBeadsFinish.ocr" "MaterialGutBeadsRead.i1y";
connectAttr "MaterialVentricularVeilBreadthFrame.o" "MaterialVentricularVeilBreadth.uv"
		;
connectAttr "MaterialVentricularVeilBreadthFrame.ofs" "MaterialVentricularVeilBreadth.fs"
		;
connectAttr "MaterialVentricularVeilLengthFrame.o" "MaterialVentricularVeilLength.uv"
		;
connectAttr "MaterialVentricularVeilLengthFrame.ofs" "MaterialVentricularVeilLength.fs"
		;
connectAttr "MaterialVentricularVeilLobularShapeMatrix.o" "MaterialVentricularVeilLobularShape.uv"
		;
connectAttr "MaterialVentricularVeilLobularShapeMatrix.ofs" "MaterialVentricularVeilLobularShape.fs"
		;
connectAttr "MaterialVentricularVeilFlankMatrix.o" "MaterialVentricularVeilFlank.uv"
		;
connectAttr "MaterialVentricularVeilFlankMatrix.ofs" "MaterialVentricularVeilFlank.fs"
		;
connectAttr "MaterialVentricularVeilIsletsMatrix.o" "MaterialVentricularVeilIslets.uv"
		;
connectAttr "MaterialVentricularVeilIsletsMatrix.ofs" "MaterialVentricularVeilIslets.fs"
		;
connectAttr "MaterialVentricularVeilSurfaceMatrix.o" "MaterialVentricularVeilSurface.uv"
		;
connectAttr "MaterialVentricularVeilSurfaceMatrix.ofs" "MaterialVentricularVeilSurface.fs"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilSpineCurveLimit.ipr"
		;
connectAttr "MaterialVentricularVeilSpineCurveLimit.opr" "MaterialVentricularVeilSpineCurve.v"
		;
connectAttr "MaterialVentricularVeilMeander0.o" "MaterialVentricularVeilMeander.i1[0]"
		;
connectAttr "MaterialVentricularVeilMeander1.o" "MaterialVentricularVeilMeander.i1[1]"
		;
connectAttr "MaterialVentricularVeilSpineCurve.ocr" "MaterialVentricularVeilMeander0.i1"
		;
connectAttr "MaterialVentricularVeilLobularShape.ocr" "MaterialVentricularVeilMeander1.i1"
		;
connectAttr "MaterialVentricularVeilMidline0.o" "MaterialVentricularVeilMidline.i1[0]"
		;
connectAttr "MaterialVentricularVeilMidline1.o" "MaterialVentricularVeilMidline.i1[1]"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilMidline0.i1"
		;
connectAttr "MaterialVentricularVeilMeander.o1" "MaterialVentricularVeilMidline1.i1"
		;
connectAttr "MaterialVentricularVeilFromMain0.o" "MaterialVentricularVeilFromMain.i1[0]"
		;
connectAttr "MaterialVentricularVeilFromMain1.o" "MaterialVentricularVeilFromMain.i1[1]"
		;
connectAttr "MaterialVentricularVeilLength.ocr" "MaterialVentricularVeilFromMain0.i1"
		;
connectAttr "MaterialVentricularVeilMidline.o1" "MaterialVentricularVeilFromMain1.i1"
		;
connectAttr "MaterialVentricularVeilFromMain.o1" "MaterialVentricularVeilCentralLimit.ipr"
		;
connectAttr "MaterialVentricularVeilCentralLimit.opr" "MaterialVentricularVeilCentral.v"
		;
connectAttr "MaterialVentricularVeilOffshoot0At0.o" "MaterialVentricularVeilOffshoot0At.i1[0]"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilOffshoot0At0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0At.o1" "MaterialVentricularVeilOffshoot0Fan.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0At.o1" "MaterialVentricularVeilOffshoot0Fan.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot0Delta0.o" "MaterialVentricularVeilOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot0Delta1.o" "MaterialVentricularVeilOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot0At.o1" "MaterialVentricularVeilOffshoot0Delta0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0Fan.o" "MaterialVentricularVeilOffshoot0Delta1.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0Tangent0.o" "MaterialVentricularVeilOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot0At.o1" "MaterialVentricularVeilOffshoot0Tangent0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0Across0.o" "MaterialVentricularVeilOffshoot0Across.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot0Across1.o" "MaterialVentricularVeilOffshoot0Across.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot0Across2.o" "MaterialVentricularVeilOffshoot0Across.i1[2]"
		;
connectAttr "MaterialVentricularVeilFromMain.o1" "MaterialVentricularVeilOffshoot0Across0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0Delta.o1" "MaterialVentricularVeilOffshoot0Across1.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilOffshoot0Across2.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0Across.o1" "MaterialVentricularVeilOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot0TipLimit.opr" "MaterialVentricularVeilOffshoot0Tip.v"
		;
connectAttr "MaterialVentricularVeilOffshoot0Tangent.o1" "MaterialVentricularVeilOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot0EndLimit.opr" "MaterialVentricularVeilOffshoot0End.v"
		;
connectAttr "MaterialVentricularVeilOffshoot0Tip.ocr" "MaterialVentricularVeilOffshoot0Reach.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot0End.ocr" "MaterialVentricularVeilOffshoot0Reach.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot1At0.o" "MaterialVentricularVeilOffshoot1At.i1[0]"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilOffshoot1At0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1At.o1" "MaterialVentricularVeilOffshoot1Fan.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1At.o1" "MaterialVentricularVeilOffshoot1Fan.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot1Delta0.o" "MaterialVentricularVeilOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot1Delta1.o" "MaterialVentricularVeilOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot1At.o1" "MaterialVentricularVeilOffshoot1Delta0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1Fan.o" "MaterialVentricularVeilOffshoot1Delta1.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1Tangent0.o" "MaterialVentricularVeilOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot1At.o1" "MaterialVentricularVeilOffshoot1Tangent0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1Across0.o" "MaterialVentricularVeilOffshoot1Across.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot1Across1.o" "MaterialVentricularVeilOffshoot1Across.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot1Across2.o" "MaterialVentricularVeilOffshoot1Across.i1[2]"
		;
connectAttr "MaterialVentricularVeilFromMain.o1" "MaterialVentricularVeilOffshoot1Across0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1Delta.o1" "MaterialVentricularVeilOffshoot1Across1.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilOffshoot1Across2.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1Across.o1" "MaterialVentricularVeilOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot1TipLimit.opr" "MaterialVentricularVeilOffshoot1Tip.v"
		;
connectAttr "MaterialVentricularVeilOffshoot1Tangent.o1" "MaterialVentricularVeilOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot1EndLimit.opr" "MaterialVentricularVeilOffshoot1End.v"
		;
connectAttr "MaterialVentricularVeilOffshoot1Tip.ocr" "MaterialVentricularVeilOffshoot1Reach.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot1End.ocr" "MaterialVentricularVeilOffshoot1Reach.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot2At0.o" "MaterialVentricularVeilOffshoot2At.i1[0]"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilOffshoot2At0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2At.o1" "MaterialVentricularVeilOffshoot2Fan.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2At.o1" "MaterialVentricularVeilOffshoot2Fan.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot2Delta0.o" "MaterialVentricularVeilOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot2Delta1.o" "MaterialVentricularVeilOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot2At.o1" "MaterialVentricularVeilOffshoot2Delta0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2Fan.o" "MaterialVentricularVeilOffshoot2Delta1.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2Tangent0.o" "MaterialVentricularVeilOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot2At.o1" "MaterialVentricularVeilOffshoot2Tangent0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2Across0.o" "MaterialVentricularVeilOffshoot2Across.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot2Across1.o" "MaterialVentricularVeilOffshoot2Across.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot2Across2.o" "MaterialVentricularVeilOffshoot2Across.i1[2]"
		;
connectAttr "MaterialVentricularVeilFromMain.o1" "MaterialVentricularVeilOffshoot2Across0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2Delta.o1" "MaterialVentricularVeilOffshoot2Across1.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilOffshoot2Across2.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2Across.o1" "MaterialVentricularVeilOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot2TipLimit.opr" "MaterialVentricularVeilOffshoot2Tip.v"
		;
connectAttr "MaterialVentricularVeilOffshoot2Tangent.o1" "MaterialVentricularVeilOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot2EndLimit.opr" "MaterialVentricularVeilOffshoot2End.v"
		;
connectAttr "MaterialVentricularVeilOffshoot2Tip.ocr" "MaterialVentricularVeilOffshoot2Reach.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot2End.ocr" "MaterialVentricularVeilOffshoot2Reach.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot3At0.o" "MaterialVentricularVeilOffshoot3At.i1[0]"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilOffshoot3At0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3At.o1" "MaterialVentricularVeilOffshoot3Fan.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3At.o1" "MaterialVentricularVeilOffshoot3Fan.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot3Delta0.o" "MaterialVentricularVeilOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot3Delta1.o" "MaterialVentricularVeilOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot3At.o1" "MaterialVentricularVeilOffshoot3Delta0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3Fan.o" "MaterialVentricularVeilOffshoot3Delta1.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3Tangent0.o" "MaterialVentricularVeilOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot3At.o1" "MaterialVentricularVeilOffshoot3Tangent0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3Across0.o" "MaterialVentricularVeilOffshoot3Across.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot3Across1.o" "MaterialVentricularVeilOffshoot3Across.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot3Across2.o" "MaterialVentricularVeilOffshoot3Across.i1[2]"
		;
connectAttr "MaterialVentricularVeilFromMain.o1" "MaterialVentricularVeilOffshoot3Across0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3Delta.o1" "MaterialVentricularVeilOffshoot3Across1.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilOffshoot3Across2.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3Across.o1" "MaterialVentricularVeilOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot3TipLimit.opr" "MaterialVentricularVeilOffshoot3Tip.v"
		;
connectAttr "MaterialVentricularVeilOffshoot3Tangent.o1" "MaterialVentricularVeilOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot3EndLimit.opr" "MaterialVentricularVeilOffshoot3End.v"
		;
connectAttr "MaterialVentricularVeilOffshoot3Tip.ocr" "MaterialVentricularVeilOffshoot3Reach.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot3End.ocr" "MaterialVentricularVeilOffshoot3Reach.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot4At0.o" "MaterialVentricularVeilOffshoot4At.i1[0]"
		;
connectAttr "MaterialVentricularVeilBreadth.ocr" "MaterialVentricularVeilOffshoot4At0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4At.o1" "MaterialVentricularVeilOffshoot4Fan.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4At.o1" "MaterialVentricularVeilOffshoot4Fan.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot4Delta0.o" "MaterialVentricularVeilOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot4Delta1.o" "MaterialVentricularVeilOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot4At.o1" "MaterialVentricularVeilOffshoot4Delta0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4Fan.o" "MaterialVentricularVeilOffshoot4Delta1.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4Tangent0.o" "MaterialVentricularVeilOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot4At.o1" "MaterialVentricularVeilOffshoot4Tangent0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4Across0.o" "MaterialVentricularVeilOffshoot4Across.i1[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot4Across1.o" "MaterialVentricularVeilOffshoot4Across.i1[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot4Across2.o" "MaterialVentricularVeilOffshoot4Across.i1[2]"
		;
connectAttr "MaterialVentricularVeilFromMain.o1" "MaterialVentricularVeilOffshoot4Across0.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4Delta.o1" "MaterialVentricularVeilOffshoot4Across1.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilOffshoot4Across2.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4Across.o1" "MaterialVentricularVeilOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot4TipLimit.opr" "MaterialVentricularVeilOffshoot4Tip.v"
		;
connectAttr "MaterialVentricularVeilOffshoot4Tangent.o1" "MaterialVentricularVeilOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialVentricularVeilOffshoot4EndLimit.opr" "MaterialVentricularVeilOffshoot4End.v"
		;
connectAttr "MaterialVentricularVeilOffshoot4Tip.ocr" "MaterialVentricularVeilOffshoot4Reach.i1"
		;
connectAttr "MaterialVentricularVeilOffshoot4End.ocr" "MaterialVentricularVeilOffshoot4Reach.i2"
		;
connectAttr "MaterialVentricularVeilOffshoot0Reach.o" "MaterialVentricularVeilFork.i[0]"
		;
connectAttr "MaterialVentricularVeilOffshoot1Reach.o" "MaterialVentricularVeilFork.i[1]"
		;
connectAttr "MaterialVentricularVeilOffshoot2Reach.o" "MaterialVentricularVeilFork.i[2]"
		;
connectAttr "MaterialVentricularVeilOffshoot3Reach.o" "MaterialVentricularVeilFork.i[3]"
		;
connectAttr "MaterialVentricularVeilOffshoot4Reach.o" "MaterialVentricularVeilFork.i[4]"
		;
connectAttr "MaterialVentricularVeilCentral.ocr" "MaterialVentricularVeilTree.i[0]"
		;
connectAttr "MaterialVentricularVeilFork.o" "MaterialVentricularVeilTree.i[1]";
connectAttr "MaterialVentricularVeilMembraneMatrix.o" "MaterialVentricularVeilMembrane.uv"
		;
connectAttr "MaterialVentricularVeilMembraneMatrix.ofs" "MaterialVentricularVeilMembrane.fs"
		;
connectAttr "MaterialVentricularVeilThreads0.o" "MaterialVentricularVeilThreads.i1[0]"
		;
connectAttr "MaterialVentricularVeilThreads1.o" "MaterialVentricularVeilThreads.i1[1]"
		;
connectAttr "MaterialVentricularVeilMembrane.ocr" "MaterialVentricularVeilThreads0.i1"
		;
connectAttr "MaterialVentricularVeilSurface.ocr" "MaterialVentricularVeilThreads1.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilAdherentLimit.ipr"
		;
connectAttr "MaterialVentricularVeilAdherentLimit.opr" "MaterialVentricularVeilAdherent.v"
		;
connectAttr "MaterialVentricularVeilAdherent.ocr" "MaterialVentricularVeilIslands.i1"
		;
connectAttr "MaterialVentricularVeilLobularShape.ocr" "MaterialVentricularVeilIslands.i2"
		;
connectAttr "MaterialVentricularVeilVeil0.o" "MaterialVentricularVeilVeil.i1[0]"
		;
connectAttr "MaterialVentricularVeilVeil1.o" "MaterialVentricularVeilVeil.i1[1]"
		;
connectAttr "MaterialVentricularVeilVeil2.o" "MaterialVentricularVeilVeil.i1[2]"
		;
connectAttr "MaterialVentricularVeilVeil3.o" "MaterialVentricularVeilVeil.i1[3]"
		;
connectAttr "MaterialVentricularVeilVeil4.o" "MaterialVentricularVeilVeil.i1[4]"
		;
connectAttr "MaterialVentricularVeilLobularShape.ocr" "MaterialVentricularVeilVeil0.i1"
		;
connectAttr "MaterialVentricularVeilTree.o" "MaterialVentricularVeilVeil1.i1";
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilVeil2.i1"
		;
connectAttr "MaterialVentricularVeilThreads.o1" "MaterialVentricularVeilVeil3.i1"
		;
connectAttr "MaterialVentricularVeilIslands.o" "MaterialVentricularVeilVeil4.i1"
		;
connectAttr "MaterialVentricularVeilAbove0.o" "MaterialVentricularVeilAbove.i1[0]"
		;
connectAttr "MaterialVentricularVeilAbove1.o" "MaterialVentricularVeilAbove.i1[1]"
		;
connectAttr "MaterialVentricularVeilAbove2.o" "MaterialVentricularVeilAbove.i1[2]"
		;
connectAttr "MaterialVentricularVeilAbove3.o" "MaterialVentricularVeilAbove.i1[3]"
		;
connectAttr "MaterialVentricularVeilAbove4.o" "MaterialVentricularVeilAbove.i1[4]"
		;
connectAttr "MaterialVentricularVeilAbove5.o" "MaterialVentricularVeilAbove.i1[5]"
		;
connectAttr "MaterialVentricularVeilLobularShape.ocr" "MaterialVentricularVeilAbove0.i1"
		;
connectAttr "MaterialVentricularVeilThreads.o1" "MaterialVentricularVeilAbove1.i1"
		;
connectAttr "MaterialVentricularVeilCentral.ocr" "MaterialVentricularVeilAbove2.i1"
		;
connectAttr "MaterialVentricularVeilFork.o" "MaterialVentricularVeilAbove3.i1";
connectAttr "MaterialVentricularVeilIslands.o" "MaterialVentricularVeilAbove4.i1"
		;
connectAttr "MaterialVentricularVeilFlank.ocr" "MaterialVentricularVeilAbove5.i1"
		;
connectAttr "MaterialVentricularVeilWetness0.o" "MaterialVentricularVeilWetness.i1[0]"
		;
connectAttr "MaterialVentricularVeilWetness1.o" "MaterialVentricularVeilWetness.i1[1]"
		;
connectAttr "MaterialVentricularVeilWetness2.o" "MaterialVentricularVeilWetness.i1[2]"
		;
connectAttr "MaterialVentricularVeilWetness3.o" "MaterialVentricularVeilWetness.i1[3]"
		;
connectAttr "MaterialVentricularVeilWetness4.o" "MaterialVentricularVeilWetness.i1[4]"
		;
connectAttr "MaterialVentricularVeilLobularShape.ocr" "MaterialVentricularVeilWetness0.i1"
		;
connectAttr "MaterialVentricularVeilIslets.ocr" "MaterialVentricularVeilWetness1.i1"
		;
connectAttr "MaterialVentricularVeilThreads.o1" "MaterialVentricularVeilWetness2.i1"
		;
connectAttr "MaterialVentricularVeilTree.o" "MaterialVentricularVeilWetness3.i1"
		;
connectAttr "MaterialVentricularVeilAdherent.ocr" "MaterialVentricularVeilWetness4.i1"
		;
connectAttr "MaterialVentricularVeilVeil.o1" "MaterialVentricularVeilColourInputLimit.ipr"
		;
connectAttr "MaterialVentricularVeilAbove.o1" "MaterialVentricularVeilReliefInputLimit.ipr"
		;
connectAttr "MaterialVentricularVeilWetness.o1" "MaterialVentricularVeilFinishInputLimit.ipr"
		;
connectAttr "MaterialVentricularVeilColourInputLimit.opr" "MaterialVentricularVeilBody.v"
		;
connectAttr "MaterialVentricularVeilFinishInputLimit.opr" "MaterialVentricularVeilFinish.v"
		;
connectAttr "MaterialVentricularVeilReliefInputLimit.opr" "MaterialVentricularVeilFieldSection.v"
		;
connectAttr "MaterialVentricularVeilBody.oc" "MaterialVentricularVeil.base_color"
		;
connectAttr "MaterialVentricularVeilFinish.ocr" "MaterialVentricularVeil.specular_roughness"
		;
connectAttr "MaterialVentricularVeilImpression.o" "MaterialVentricularVeil.n";
connectAttr "MaterialVentricularVeilBody.oc" "MaterialVentricularVeil.subsurface_color"
		;
connectAttr "MaterialVentricularVeilBody.oc" "MaterialVentricularVeil.transmission_color"
		;
connectAttr "MaterialVentricularVeilFieldSection.ocr" "MaterialVentricularVeilImpression.bv"
		;
connectAttr "MaterialVentricularVeil.out" "MaterialVentricularVeilCasting.ss";
connectAttr "MaterialVentricularVeilCouponShape.iog" "MaterialVentricularVeilCasting.dsm"
		 -na;
connectAttr "MaterialVentricularVeilCasting.msg" "materialInfo3.sg";
connectAttr "polyCube3.out" "polyBevel3.ip";
connectAttr "MaterialVentricularVeilCouponShape.wm" "polyBevel3.mp";
connectAttr "MaterialVentricularVeilFieldSection.ocr" "MaterialVentricularVeilRead.i1x"
		;
connectAttr "MaterialVentricularVeilFinish.ocr" "MaterialVentricularVeilRead.i1y"
		;
connectAttr "MaterialCoronaryBedBreadthFrame.o" "MaterialCoronaryBedBreadth.uv";
connectAttr "MaterialCoronaryBedBreadthFrame.ofs" "MaterialCoronaryBedBreadth.fs"
		;
connectAttr "MaterialCoronaryBedLengthFrame.o" "MaterialCoronaryBedLength.uv";
connectAttr "MaterialCoronaryBedLengthFrame.ofs" "MaterialCoronaryBedLength.fs";
connectAttr "MaterialCoronaryBedLobularShapeMatrix.o" "MaterialCoronaryBedLobularShape.uv"
		;
connectAttr "MaterialCoronaryBedLobularShapeMatrix.ofs" "MaterialCoronaryBedLobularShape.fs"
		;
connectAttr "MaterialCoronaryBedFlankMatrix.o" "MaterialCoronaryBedFlank.uv";
connectAttr "MaterialCoronaryBedFlankMatrix.ofs" "MaterialCoronaryBedFlank.fs";
connectAttr "MaterialCoronaryBedIsletsMatrix.o" "MaterialCoronaryBedIslets.uv";
connectAttr "MaterialCoronaryBedIsletsMatrix.ofs" "MaterialCoronaryBedIslets.fs"
		;
connectAttr "MaterialCoronaryBedSurfaceMatrix.o" "MaterialCoronaryBedSurface.uv"
		;
connectAttr "MaterialCoronaryBedSurfaceMatrix.ofs" "MaterialCoronaryBedSurface.fs"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedSpineCurveLimit.ipr"
		;
connectAttr "MaterialCoronaryBedSpineCurveLimit.opr" "MaterialCoronaryBedSpineCurve.v"
		;
connectAttr "MaterialCoronaryBedMeander0.o" "MaterialCoronaryBedMeander.i1[0]";
connectAttr "MaterialCoronaryBedMeander1.o" "MaterialCoronaryBedMeander.i1[1]";
connectAttr "MaterialCoronaryBedSpineCurve.ocr" "MaterialCoronaryBedMeander0.i1"
		;
connectAttr "MaterialCoronaryBedLobularShape.ocr" "MaterialCoronaryBedMeander1.i1"
		;
connectAttr "MaterialCoronaryBedMidline0.o" "MaterialCoronaryBedMidline.i1[0]";
connectAttr "MaterialCoronaryBedMidline1.o" "MaterialCoronaryBedMidline.i1[1]";
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedMidline0.i1";
connectAttr "MaterialCoronaryBedMeander.o1" "MaterialCoronaryBedMidline1.i1";
connectAttr "MaterialCoronaryBedFromMain0.o" "MaterialCoronaryBedFromMain.i1[0]"
		;
connectAttr "MaterialCoronaryBedFromMain1.o" "MaterialCoronaryBedFromMain.i1[1]"
		;
connectAttr "MaterialCoronaryBedLength.ocr" "MaterialCoronaryBedFromMain0.i1";
connectAttr "MaterialCoronaryBedMidline.o1" "MaterialCoronaryBedFromMain1.i1";
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedCentralLimit.ipr"
		;
connectAttr "MaterialCoronaryBedCentralLimit.opr" "MaterialCoronaryBedCentral.v"
		;
connectAttr "MaterialCoronaryBedOffshoot0At0.o" "MaterialCoronaryBedOffshoot0At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot0At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0At.o1" "MaterialCoronaryBedOffshoot0Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0At.o1" "MaterialCoronaryBedOffshoot0Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot0Delta0.o" "MaterialCoronaryBedOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot0Delta1.o" "MaterialCoronaryBedOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot0At.o1" "MaterialCoronaryBedOffshoot0Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0Fan.o" "MaterialCoronaryBedOffshoot0Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0Tangent0.o" "MaterialCoronaryBedOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot0At.o1" "MaterialCoronaryBedOffshoot0Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0Across0.o" "MaterialCoronaryBedOffshoot0Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot0Across1.o" "MaterialCoronaryBedOffshoot0Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot0Across2.o" "MaterialCoronaryBedOffshoot0Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot0Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0Delta.o1" "MaterialCoronaryBedOffshoot0Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot0Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0Across.o1" "MaterialCoronaryBedOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot0TipLimit.opr" "MaterialCoronaryBedOffshoot0Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot0Tangent.o1" "MaterialCoronaryBedOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot0EndLimit.opr" "MaterialCoronaryBedOffshoot0End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot0Tip.ocr" "MaterialCoronaryBedOffshoot0Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot0End.ocr" "MaterialCoronaryBedOffshoot0Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot1At0.o" "MaterialCoronaryBedOffshoot1At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot1At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1At.o1" "MaterialCoronaryBedOffshoot1Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1At.o1" "MaterialCoronaryBedOffshoot1Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot1Delta0.o" "MaterialCoronaryBedOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot1Delta1.o" "MaterialCoronaryBedOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot1At.o1" "MaterialCoronaryBedOffshoot1Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1Fan.o" "MaterialCoronaryBedOffshoot1Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1Tangent0.o" "MaterialCoronaryBedOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot1At.o1" "MaterialCoronaryBedOffshoot1Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1Across0.o" "MaterialCoronaryBedOffshoot1Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot1Across1.o" "MaterialCoronaryBedOffshoot1Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot1Across2.o" "MaterialCoronaryBedOffshoot1Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot1Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1Delta.o1" "MaterialCoronaryBedOffshoot1Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot1Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1Across.o1" "MaterialCoronaryBedOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot1TipLimit.opr" "MaterialCoronaryBedOffshoot1Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot1Tangent.o1" "MaterialCoronaryBedOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot1EndLimit.opr" "MaterialCoronaryBedOffshoot1End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot1Tip.ocr" "MaterialCoronaryBedOffshoot1Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot1End.ocr" "MaterialCoronaryBedOffshoot1Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot2At0.o" "MaterialCoronaryBedOffshoot2At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot2At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2At.o1" "MaterialCoronaryBedOffshoot2Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2At.o1" "MaterialCoronaryBedOffshoot2Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot2Delta0.o" "MaterialCoronaryBedOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot2Delta1.o" "MaterialCoronaryBedOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot2At.o1" "MaterialCoronaryBedOffshoot2Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2Fan.o" "MaterialCoronaryBedOffshoot2Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2Tangent0.o" "MaterialCoronaryBedOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot2At.o1" "MaterialCoronaryBedOffshoot2Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2Across0.o" "MaterialCoronaryBedOffshoot2Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot2Across1.o" "MaterialCoronaryBedOffshoot2Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot2Across2.o" "MaterialCoronaryBedOffshoot2Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot2Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2Delta.o1" "MaterialCoronaryBedOffshoot2Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot2Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2Across.o1" "MaterialCoronaryBedOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot2TipLimit.opr" "MaterialCoronaryBedOffshoot2Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot2Tangent.o1" "MaterialCoronaryBedOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot2EndLimit.opr" "MaterialCoronaryBedOffshoot2End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot2Tip.ocr" "MaterialCoronaryBedOffshoot2Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot2End.ocr" "MaterialCoronaryBedOffshoot2Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot3At0.o" "MaterialCoronaryBedOffshoot3At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot3At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3At.o1" "MaterialCoronaryBedOffshoot3Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3At.o1" "MaterialCoronaryBedOffshoot3Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot3Delta0.o" "MaterialCoronaryBedOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot3Delta1.o" "MaterialCoronaryBedOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot3At.o1" "MaterialCoronaryBedOffshoot3Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3Fan.o" "MaterialCoronaryBedOffshoot3Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3Tangent0.o" "MaterialCoronaryBedOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot3At.o1" "MaterialCoronaryBedOffshoot3Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3Across0.o" "MaterialCoronaryBedOffshoot3Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot3Across1.o" "MaterialCoronaryBedOffshoot3Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot3Across2.o" "MaterialCoronaryBedOffshoot3Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot3Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3Delta.o1" "MaterialCoronaryBedOffshoot3Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot3Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3Across.o1" "MaterialCoronaryBedOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot3TipLimit.opr" "MaterialCoronaryBedOffshoot3Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot3Tangent.o1" "MaterialCoronaryBedOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot3EndLimit.opr" "MaterialCoronaryBedOffshoot3End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot3Tip.ocr" "MaterialCoronaryBedOffshoot3Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot3End.ocr" "MaterialCoronaryBedOffshoot3Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot4At0.o" "MaterialCoronaryBedOffshoot4At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot4At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4At.o1" "MaterialCoronaryBedOffshoot4Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4At.o1" "MaterialCoronaryBedOffshoot4Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot4Delta0.o" "MaterialCoronaryBedOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot4Delta1.o" "MaterialCoronaryBedOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot4At.o1" "MaterialCoronaryBedOffshoot4Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4Fan.o" "MaterialCoronaryBedOffshoot4Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4Tangent0.o" "MaterialCoronaryBedOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot4At.o1" "MaterialCoronaryBedOffshoot4Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4Across0.o" "MaterialCoronaryBedOffshoot4Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot4Across1.o" "MaterialCoronaryBedOffshoot4Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot4Across2.o" "MaterialCoronaryBedOffshoot4Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot4Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4Delta.o1" "MaterialCoronaryBedOffshoot4Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot4Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4Across.o1" "MaterialCoronaryBedOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot4TipLimit.opr" "MaterialCoronaryBedOffshoot4Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot4Tangent.o1" "MaterialCoronaryBedOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot4EndLimit.opr" "MaterialCoronaryBedOffshoot4End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot4Tip.ocr" "MaterialCoronaryBedOffshoot4Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot4End.ocr" "MaterialCoronaryBedOffshoot4Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot5At0.o" "MaterialCoronaryBedOffshoot5At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot5At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5At.o1" "MaterialCoronaryBedOffshoot5Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5At.o1" "MaterialCoronaryBedOffshoot5Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot5Delta0.o" "MaterialCoronaryBedOffshoot5Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot5Delta1.o" "MaterialCoronaryBedOffshoot5Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot5At.o1" "MaterialCoronaryBedOffshoot5Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5Fan.o" "MaterialCoronaryBedOffshoot5Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5Tangent0.o" "MaterialCoronaryBedOffshoot5Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot5At.o1" "MaterialCoronaryBedOffshoot5Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5Across0.o" "MaterialCoronaryBedOffshoot5Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot5Across1.o" "MaterialCoronaryBedOffshoot5Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot5Across2.o" "MaterialCoronaryBedOffshoot5Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot5Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5Delta.o1" "MaterialCoronaryBedOffshoot5Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot5Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5Across.o1" "MaterialCoronaryBedOffshoot5TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot5TipLimit.opr" "MaterialCoronaryBedOffshoot5Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot5Tangent.o1" "MaterialCoronaryBedOffshoot5EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot5EndLimit.opr" "MaterialCoronaryBedOffshoot5End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot5Tip.ocr" "MaterialCoronaryBedOffshoot5Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot5End.ocr" "MaterialCoronaryBedOffshoot5Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot6At0.o" "MaterialCoronaryBedOffshoot6At.i1[0]"
		;
connectAttr "MaterialCoronaryBedBreadth.ocr" "MaterialCoronaryBedOffshoot6At0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6At.o1" "MaterialCoronaryBedOffshoot6Fan.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6At.o1" "MaterialCoronaryBedOffshoot6Fan.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot6Delta0.o" "MaterialCoronaryBedOffshoot6Delta.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot6Delta1.o" "MaterialCoronaryBedOffshoot6Delta.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot6At.o1" "MaterialCoronaryBedOffshoot6Delta0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6Fan.o" "MaterialCoronaryBedOffshoot6Delta1.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6Tangent0.o" "MaterialCoronaryBedOffshoot6Tangent.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot6At.o1" "MaterialCoronaryBedOffshoot6Tangent0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6Across0.o" "MaterialCoronaryBedOffshoot6Across.i1[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot6Across1.o" "MaterialCoronaryBedOffshoot6Across.i1[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot6Across2.o" "MaterialCoronaryBedOffshoot6Across.i1[2]"
		;
connectAttr "MaterialCoronaryBedFromMain.o1" "MaterialCoronaryBedOffshoot6Across0.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6Delta.o1" "MaterialCoronaryBedOffshoot6Across1.i1"
		;
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedOffshoot6Across2.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6Across.o1" "MaterialCoronaryBedOffshoot6TipLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot6TipLimit.opr" "MaterialCoronaryBedOffshoot6Tip.v"
		;
connectAttr "MaterialCoronaryBedOffshoot6Tangent.o1" "MaterialCoronaryBedOffshoot6EndLimit.ipr"
		;
connectAttr "MaterialCoronaryBedOffshoot6EndLimit.opr" "MaterialCoronaryBedOffshoot6End.v"
		;
connectAttr "MaterialCoronaryBedOffshoot6Tip.ocr" "MaterialCoronaryBedOffshoot6Reach.i1"
		;
connectAttr "MaterialCoronaryBedOffshoot6End.ocr" "MaterialCoronaryBedOffshoot6Reach.i2"
		;
connectAttr "MaterialCoronaryBedOffshoot0Reach.o" "MaterialCoronaryBedFork.i[0]"
		;
connectAttr "MaterialCoronaryBedOffshoot1Reach.o" "MaterialCoronaryBedFork.i[1]"
		;
connectAttr "MaterialCoronaryBedOffshoot2Reach.o" "MaterialCoronaryBedFork.i[2]"
		;
connectAttr "MaterialCoronaryBedOffshoot3Reach.o" "MaterialCoronaryBedFork.i[3]"
		;
connectAttr "MaterialCoronaryBedOffshoot4Reach.o" "MaterialCoronaryBedFork.i[4]"
		;
connectAttr "MaterialCoronaryBedOffshoot5Reach.o" "MaterialCoronaryBedFork.i[5]"
		;
connectAttr "MaterialCoronaryBedOffshoot6Reach.o" "MaterialCoronaryBedFork.i[6]"
		;
connectAttr "MaterialCoronaryBedCentral.ocr" "MaterialCoronaryBedTree.i[0]";
connectAttr "MaterialCoronaryBedFork.o" "MaterialCoronaryBedTree.i[1]";
connectAttr "MaterialCoronaryBedMembraneMatrix.o" "MaterialCoronaryBedMembrane.uv"
		;
connectAttr "MaterialCoronaryBedMembraneMatrix.ofs" "MaterialCoronaryBedMembrane.fs"
		;
connectAttr "MaterialCoronaryBedThreads0.o" "MaterialCoronaryBedThreads.i1[0]";
connectAttr "MaterialCoronaryBedThreads1.o" "MaterialCoronaryBedThreads.i1[1]";
connectAttr "MaterialCoronaryBedMembrane.ocr" "MaterialCoronaryBedThreads0.i1";
connectAttr "MaterialCoronaryBedSurface.ocr" "MaterialCoronaryBedThreads1.i1";
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedAdherentLimit.ipr"
		;
connectAttr "MaterialCoronaryBedAdherentLimit.opr" "MaterialCoronaryBedAdherent.v"
		;
connectAttr "MaterialCoronaryBedAdherent.ocr" "MaterialCoronaryBedIslands.i1";
connectAttr "MaterialCoronaryBedLobularShape.ocr" "MaterialCoronaryBedIslands.i2"
		;
connectAttr "MaterialCoronaryBedVeil0.o" "MaterialCoronaryBedVeil.i1[0]";
connectAttr "MaterialCoronaryBedVeil1.o" "MaterialCoronaryBedVeil.i1[1]";
connectAttr "MaterialCoronaryBedVeil2.o" "MaterialCoronaryBedVeil.i1[2]";
connectAttr "MaterialCoronaryBedVeil3.o" "MaterialCoronaryBedVeil.i1[3]";
connectAttr "MaterialCoronaryBedVeil4.o" "MaterialCoronaryBedVeil.i1[4]";
connectAttr "MaterialCoronaryBedLobularShape.ocr" "MaterialCoronaryBedVeil0.i1";
connectAttr "MaterialCoronaryBedTree.o" "MaterialCoronaryBedVeil1.i1";
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedVeil2.i1";
connectAttr "MaterialCoronaryBedThreads.o1" "MaterialCoronaryBedVeil3.i1";
connectAttr "MaterialCoronaryBedIslands.o" "MaterialCoronaryBedVeil4.i1";
connectAttr "MaterialCoronaryBedAbove0.o" "MaterialCoronaryBedAbove.i1[0]";
connectAttr "MaterialCoronaryBedAbove1.o" "MaterialCoronaryBedAbove.i1[1]";
connectAttr "MaterialCoronaryBedAbove2.o" "MaterialCoronaryBedAbove.i1[2]";
connectAttr "MaterialCoronaryBedAbove3.o" "MaterialCoronaryBedAbove.i1[3]";
connectAttr "MaterialCoronaryBedAbove4.o" "MaterialCoronaryBedAbove.i1[4]";
connectAttr "MaterialCoronaryBedAbove5.o" "MaterialCoronaryBedAbove.i1[5]";
connectAttr "MaterialCoronaryBedLobularShape.ocr" "MaterialCoronaryBedAbove0.i1"
		;
connectAttr "MaterialCoronaryBedThreads.o1" "MaterialCoronaryBedAbove1.i1";
connectAttr "MaterialCoronaryBedCentral.ocr" "MaterialCoronaryBedAbove2.i1";
connectAttr "MaterialCoronaryBedFork.o" "MaterialCoronaryBedAbove3.i1";
connectAttr "MaterialCoronaryBedIslands.o" "MaterialCoronaryBedAbove4.i1";
connectAttr "MaterialCoronaryBedFlank.ocr" "MaterialCoronaryBedAbove5.i1";
connectAttr "MaterialCoronaryBedWetness0.o" "MaterialCoronaryBedWetness.i1[0]";
connectAttr "MaterialCoronaryBedWetness1.o" "MaterialCoronaryBedWetness.i1[1]";
connectAttr "MaterialCoronaryBedWetness2.o" "MaterialCoronaryBedWetness.i1[2]";
connectAttr "MaterialCoronaryBedWetness3.o" "MaterialCoronaryBedWetness.i1[3]";
connectAttr "MaterialCoronaryBedWetness4.o" "MaterialCoronaryBedWetness.i1[4]";
connectAttr "MaterialCoronaryBedLobularShape.ocr" "MaterialCoronaryBedWetness0.i1"
		;
connectAttr "MaterialCoronaryBedIslets.ocr" "MaterialCoronaryBedWetness1.i1";
connectAttr "MaterialCoronaryBedThreads.o1" "MaterialCoronaryBedWetness2.i1";
connectAttr "MaterialCoronaryBedTree.o" "MaterialCoronaryBedWetness3.i1";
connectAttr "MaterialCoronaryBedAdherent.ocr" "MaterialCoronaryBedWetness4.i1";
connectAttr "MaterialCoronaryBedVeil.o1" "MaterialCoronaryBedColourInputLimit.ipr"
		;
connectAttr "MaterialCoronaryBedAbove.o1" "MaterialCoronaryBedReliefInputLimit.ipr"
		;
connectAttr "MaterialCoronaryBedWetness.o1" "MaterialCoronaryBedFinishInputLimit.ipr"
		;
connectAttr "MaterialCoronaryBedColourInputLimit.opr" "MaterialCoronaryBedBody.v"
		;
connectAttr "MaterialCoronaryBedFinishInputLimit.opr" "MaterialCoronaryBedFinish.v"
		;
connectAttr "MaterialCoronaryBedReliefInputLimit.opr" "MaterialCoronaryBedFieldSection.v"
		;
connectAttr "MaterialCoronaryBedBody.oc" "MaterialCoronaryBed.base_color";
connectAttr "MaterialCoronaryBedFinish.ocr" "MaterialCoronaryBed.specular_roughness"
		;
connectAttr "MaterialCoronaryBedImpression.o" "MaterialCoronaryBed.n";
connectAttr "MaterialCoronaryBedBody.oc" "MaterialCoronaryBed.subsurface_color";
connectAttr "MaterialCoronaryBedFieldSection.ocr" "MaterialCoronaryBedImpression.bv"
		;
connectAttr "MaterialCoronaryBed.out" "MaterialCoronaryBedCasting.ss";
connectAttr "MaterialCoronaryBedCouponShape.iog" "MaterialCoronaryBedCasting.dsm"
		 -na;
connectAttr "MaterialCoronaryBedCasting.msg" "materialInfo4.sg";
connectAttr "polyCube4.out" "polyBevel4.ip";
connectAttr "MaterialCoronaryBedCouponShape.wm" "polyBevel4.mp";
connectAttr "MaterialCoronaryBedFieldSection.ocr" "MaterialCoronaryBedRead.i1x";
connectAttr "MaterialCoronaryBedFinish.ocr" "MaterialCoronaryBedRead.i1y";
connectAttr "MaterialPleuralLustreBreadthFrame.o" "MaterialPleuralLustreBreadth.uv"
		;
connectAttr "MaterialPleuralLustreBreadthFrame.ofs" "MaterialPleuralLustreBreadth.fs"
		;
connectAttr "MaterialPleuralLustreLengthFrame.o" "MaterialPleuralLustreLength.uv"
		;
connectAttr "MaterialPleuralLustreLengthFrame.ofs" "MaterialPleuralLustreLength.fs"
		;
connectAttr "MaterialPleuralLustreLobularShapeMatrix.o" "MaterialPleuralLustreLobularShape.uv"
		;
connectAttr "MaterialPleuralLustreLobularShapeMatrix.ofs" "MaterialPleuralLustreLobularShape.fs"
		;
connectAttr "MaterialPleuralLustreFlankMatrix.o" "MaterialPleuralLustreFlank.uv"
		;
connectAttr "MaterialPleuralLustreFlankMatrix.ofs" "MaterialPleuralLustreFlank.fs"
		;
connectAttr "MaterialPleuralLustreIsletsMatrix.o" "MaterialPleuralLustreIslets.uv"
		;
connectAttr "MaterialPleuralLustreIsletsMatrix.ofs" "MaterialPleuralLustreIslets.fs"
		;
connectAttr "MaterialPleuralLustreSurfaceMatrix.o" "MaterialPleuralLustreSurface.uv"
		;
connectAttr "MaterialPleuralLustreSurfaceMatrix.ofs" "MaterialPleuralLustreSurface.fs"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreSpineCurveLimit.ipr"
		;
connectAttr "MaterialPleuralLustreSpineCurveLimit.opr" "MaterialPleuralLustreSpineCurve.v"
		;
connectAttr "MaterialPleuralLustreMeander0.o" "MaterialPleuralLustreMeander.i1[0]"
		;
connectAttr "MaterialPleuralLustreMeander1.o" "MaterialPleuralLustreMeander.i1[1]"
		;
connectAttr "MaterialPleuralLustreSpineCurve.ocr" "MaterialPleuralLustreMeander0.i1"
		;
connectAttr "MaterialPleuralLustreLobularShape.ocr" "MaterialPleuralLustreMeander1.i1"
		;
connectAttr "MaterialPleuralLustreMidline0.o" "MaterialPleuralLustreMidline.i1[0]"
		;
connectAttr "MaterialPleuralLustreMidline1.o" "MaterialPleuralLustreMidline.i1[1]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreMidline0.i1"
		;
connectAttr "MaterialPleuralLustreMeander.o1" "MaterialPleuralLustreMidline1.i1"
		;
connectAttr "MaterialPleuralLustreFromMain0.o" "MaterialPleuralLustreFromMain.i1[0]"
		;
connectAttr "MaterialPleuralLustreFromMain1.o" "MaterialPleuralLustreFromMain.i1[1]"
		;
connectAttr "MaterialPleuralLustreBreadth.ocr" "MaterialPleuralLustreFromMain0.i1"
		;
connectAttr "MaterialPleuralLustreMidline.o1" "MaterialPleuralLustreFromMain1.i1"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreCentralLimit.ipr"
		;
connectAttr "MaterialPleuralLustreCentralLimit.opr" "MaterialPleuralLustreCentral.v"
		;
connectAttr "MaterialPleuralLustreOffshoot0At0.o" "MaterialPleuralLustreOffshoot0At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot0At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0At.o1" "MaterialPleuralLustreOffshoot0Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0At.o1" "MaterialPleuralLustreOffshoot0Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot0Delta0.o" "MaterialPleuralLustreOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot0Delta1.o" "MaterialPleuralLustreOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot0At.o1" "MaterialPleuralLustreOffshoot0Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0Fan.o" "MaterialPleuralLustreOffshoot0Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0Tangent0.o" "MaterialPleuralLustreOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot0At.o1" "MaterialPleuralLustreOffshoot0Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0Across0.o" "MaterialPleuralLustreOffshoot0Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot0Across1.o" "MaterialPleuralLustreOffshoot0Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot0Across2.o" "MaterialPleuralLustreOffshoot0Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot0Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0Delta.o1" "MaterialPleuralLustreOffshoot0Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot0Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0Across.o1" "MaterialPleuralLustreOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot0TipLimit.opr" "MaterialPleuralLustreOffshoot0Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot0Tangent.o1" "MaterialPleuralLustreOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot0EndLimit.opr" "MaterialPleuralLustreOffshoot0End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot0Tip.ocr" "MaterialPleuralLustreOffshoot0Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot0End.ocr" "MaterialPleuralLustreOffshoot0Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot1At0.o" "MaterialPleuralLustreOffshoot1At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot1At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1At.o1" "MaterialPleuralLustreOffshoot1Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1At.o1" "MaterialPleuralLustreOffshoot1Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot1Delta0.o" "MaterialPleuralLustreOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot1Delta1.o" "MaterialPleuralLustreOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot1At.o1" "MaterialPleuralLustreOffshoot1Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1Fan.o" "MaterialPleuralLustreOffshoot1Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1Tangent0.o" "MaterialPleuralLustreOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot1At.o1" "MaterialPleuralLustreOffshoot1Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1Across0.o" "MaterialPleuralLustreOffshoot1Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot1Across1.o" "MaterialPleuralLustreOffshoot1Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot1Across2.o" "MaterialPleuralLustreOffshoot1Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot1Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1Delta.o1" "MaterialPleuralLustreOffshoot1Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot1Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1Across.o1" "MaterialPleuralLustreOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot1TipLimit.opr" "MaterialPleuralLustreOffshoot1Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot1Tangent.o1" "MaterialPleuralLustreOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot1EndLimit.opr" "MaterialPleuralLustreOffshoot1End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot1Tip.ocr" "MaterialPleuralLustreOffshoot1Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot1End.ocr" "MaterialPleuralLustreOffshoot1Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot2At0.o" "MaterialPleuralLustreOffshoot2At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot2At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2At.o1" "MaterialPleuralLustreOffshoot2Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2At.o1" "MaterialPleuralLustreOffshoot2Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot2Delta0.o" "MaterialPleuralLustreOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot2Delta1.o" "MaterialPleuralLustreOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot2At.o1" "MaterialPleuralLustreOffshoot2Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2Fan.o" "MaterialPleuralLustreOffshoot2Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2Tangent0.o" "MaterialPleuralLustreOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot2At.o1" "MaterialPleuralLustreOffshoot2Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2Across0.o" "MaterialPleuralLustreOffshoot2Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot2Across1.o" "MaterialPleuralLustreOffshoot2Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot2Across2.o" "MaterialPleuralLustreOffshoot2Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot2Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2Delta.o1" "MaterialPleuralLustreOffshoot2Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot2Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2Across.o1" "MaterialPleuralLustreOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot2TipLimit.opr" "MaterialPleuralLustreOffshoot2Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot2Tangent.o1" "MaterialPleuralLustreOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot2EndLimit.opr" "MaterialPleuralLustreOffshoot2End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot2Tip.ocr" "MaterialPleuralLustreOffshoot2Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot2End.ocr" "MaterialPleuralLustreOffshoot2Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot3At0.o" "MaterialPleuralLustreOffshoot3At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot3At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3At.o1" "MaterialPleuralLustreOffshoot3Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3At.o1" "MaterialPleuralLustreOffshoot3Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot3Delta0.o" "MaterialPleuralLustreOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot3Delta1.o" "MaterialPleuralLustreOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot3At.o1" "MaterialPleuralLustreOffshoot3Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3Fan.o" "MaterialPleuralLustreOffshoot3Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3Tangent0.o" "MaterialPleuralLustreOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot3At.o1" "MaterialPleuralLustreOffshoot3Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3Across0.o" "MaterialPleuralLustreOffshoot3Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot3Across1.o" "MaterialPleuralLustreOffshoot3Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot3Across2.o" "MaterialPleuralLustreOffshoot3Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot3Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3Delta.o1" "MaterialPleuralLustreOffshoot3Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot3Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3Across.o1" "MaterialPleuralLustreOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot3TipLimit.opr" "MaterialPleuralLustreOffshoot3Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot3Tangent.o1" "MaterialPleuralLustreOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot3EndLimit.opr" "MaterialPleuralLustreOffshoot3End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot3Tip.ocr" "MaterialPleuralLustreOffshoot3Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot3End.ocr" "MaterialPleuralLustreOffshoot3Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot4At0.o" "MaterialPleuralLustreOffshoot4At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot4At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4At.o1" "MaterialPleuralLustreOffshoot4Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4At.o1" "MaterialPleuralLustreOffshoot4Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot4Delta0.o" "MaterialPleuralLustreOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot4Delta1.o" "MaterialPleuralLustreOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot4At.o1" "MaterialPleuralLustreOffshoot4Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4Fan.o" "MaterialPleuralLustreOffshoot4Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4Tangent0.o" "MaterialPleuralLustreOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot4At.o1" "MaterialPleuralLustreOffshoot4Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4Across0.o" "MaterialPleuralLustreOffshoot4Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot4Across1.o" "MaterialPleuralLustreOffshoot4Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot4Across2.o" "MaterialPleuralLustreOffshoot4Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot4Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4Delta.o1" "MaterialPleuralLustreOffshoot4Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot4Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4Across.o1" "MaterialPleuralLustreOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot4TipLimit.opr" "MaterialPleuralLustreOffshoot4Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot4Tangent.o1" "MaterialPleuralLustreOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot4EndLimit.opr" "MaterialPleuralLustreOffshoot4End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot4Tip.ocr" "MaterialPleuralLustreOffshoot4Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot4End.ocr" "MaterialPleuralLustreOffshoot4Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot5At0.o" "MaterialPleuralLustreOffshoot5At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot5At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5At.o1" "MaterialPleuralLustreOffshoot5Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5At.o1" "MaterialPleuralLustreOffshoot5Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot5Delta0.o" "MaterialPleuralLustreOffshoot5Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot5Delta1.o" "MaterialPleuralLustreOffshoot5Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot5At.o1" "MaterialPleuralLustreOffshoot5Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5Fan.o" "MaterialPleuralLustreOffshoot5Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5Tangent0.o" "MaterialPleuralLustreOffshoot5Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot5At.o1" "MaterialPleuralLustreOffshoot5Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5Across0.o" "MaterialPleuralLustreOffshoot5Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot5Across1.o" "MaterialPleuralLustreOffshoot5Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot5Across2.o" "MaterialPleuralLustreOffshoot5Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot5Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5Delta.o1" "MaterialPleuralLustreOffshoot5Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot5Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5Across.o1" "MaterialPleuralLustreOffshoot5TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot5TipLimit.opr" "MaterialPleuralLustreOffshoot5Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot5Tangent.o1" "MaterialPleuralLustreOffshoot5EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot5EndLimit.opr" "MaterialPleuralLustreOffshoot5End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot5Tip.ocr" "MaterialPleuralLustreOffshoot5Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot5End.ocr" "MaterialPleuralLustreOffshoot5Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot6At0.o" "MaterialPleuralLustreOffshoot6At.i1[0]"
		;
connectAttr "MaterialPleuralLustreLength.ocr" "MaterialPleuralLustreOffshoot6At0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6At.o1" "MaterialPleuralLustreOffshoot6Fan.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6At.o1" "MaterialPleuralLustreOffshoot6Fan.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot6Delta0.o" "MaterialPleuralLustreOffshoot6Delta.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot6Delta1.o" "MaterialPleuralLustreOffshoot6Delta.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot6At.o1" "MaterialPleuralLustreOffshoot6Delta0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6Fan.o" "MaterialPleuralLustreOffshoot6Delta1.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6Tangent0.o" "MaterialPleuralLustreOffshoot6Tangent.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot6At.o1" "MaterialPleuralLustreOffshoot6Tangent0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6Across0.o" "MaterialPleuralLustreOffshoot6Across.i1[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot6Across1.o" "MaterialPleuralLustreOffshoot6Across.i1[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot6Across2.o" "MaterialPleuralLustreOffshoot6Across.i1[2]"
		;
connectAttr "MaterialPleuralLustreFromMain.o1" "MaterialPleuralLustreOffshoot6Across0.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6Delta.o1" "MaterialPleuralLustreOffshoot6Across1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreOffshoot6Across2.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6Across.o1" "MaterialPleuralLustreOffshoot6TipLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot6TipLimit.opr" "MaterialPleuralLustreOffshoot6Tip.v"
		;
connectAttr "MaterialPleuralLustreOffshoot6Tangent.o1" "MaterialPleuralLustreOffshoot6EndLimit.ipr"
		;
connectAttr "MaterialPleuralLustreOffshoot6EndLimit.opr" "MaterialPleuralLustreOffshoot6End.v"
		;
connectAttr "MaterialPleuralLustreOffshoot6Tip.ocr" "MaterialPleuralLustreOffshoot6Reach.i1"
		;
connectAttr "MaterialPleuralLustreOffshoot6End.ocr" "MaterialPleuralLustreOffshoot6Reach.i2"
		;
connectAttr "MaterialPleuralLustreOffshoot0Reach.o" "MaterialPleuralLustreFork.i[0]"
		;
connectAttr "MaterialPleuralLustreOffshoot1Reach.o" "MaterialPleuralLustreFork.i[1]"
		;
connectAttr "MaterialPleuralLustreOffshoot2Reach.o" "MaterialPleuralLustreFork.i[2]"
		;
connectAttr "MaterialPleuralLustreOffshoot3Reach.o" "MaterialPleuralLustreFork.i[3]"
		;
connectAttr "MaterialPleuralLustreOffshoot4Reach.o" "MaterialPleuralLustreFork.i[4]"
		;
connectAttr "MaterialPleuralLustreOffshoot5Reach.o" "MaterialPleuralLustreFork.i[5]"
		;
connectAttr "MaterialPleuralLustreOffshoot6Reach.o" "MaterialPleuralLustreFork.i[6]"
		;
connectAttr "MaterialPleuralLustreCentral.ocr" "MaterialPleuralLustreTree.i[0]";
connectAttr "MaterialPleuralLustreFork.o" "MaterialPleuralLustreTree.i[1]";
connectAttr "MaterialPleuralLustreMembraneMatrix.o" "MaterialPleuralLustreMembrane.uv"
		;
connectAttr "MaterialPleuralLustreMembraneMatrix.ofs" "MaterialPleuralLustreMembrane.fs"
		;
connectAttr "MaterialPleuralLustreThreads0.o" "MaterialPleuralLustreThreads.i1[0]"
		;
connectAttr "MaterialPleuralLustreThreads1.o" "MaterialPleuralLustreThreads.i1[1]"
		;
connectAttr "MaterialPleuralLustreMembrane.ocr" "MaterialPleuralLustreThreads0.i1"
		;
connectAttr "MaterialPleuralLustreSurface.ocr" "MaterialPleuralLustreThreads1.i1"
		;
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreAdherentLimit.ipr"
		;
connectAttr "MaterialPleuralLustreAdherentLimit.opr" "MaterialPleuralLustreAdherent.v"
		;
connectAttr "MaterialPleuralLustreAdherent.ocr" "MaterialPleuralLustreIslands.i1"
		;
connectAttr "MaterialPleuralLustreLobularShape.ocr" "MaterialPleuralLustreIslands.i2"
		;
connectAttr "MaterialPleuralLustreVeil0.o" "MaterialPleuralLustreVeil.i1[0]";
connectAttr "MaterialPleuralLustreVeil1.o" "MaterialPleuralLustreVeil.i1[1]";
connectAttr "MaterialPleuralLustreVeil2.o" "MaterialPleuralLustreVeil.i1[2]";
connectAttr "MaterialPleuralLustreVeil3.o" "MaterialPleuralLustreVeil.i1[3]";
connectAttr "MaterialPleuralLustreVeil4.o" "MaterialPleuralLustreVeil.i1[4]";
connectAttr "MaterialPleuralLustreLobularShape.ocr" "MaterialPleuralLustreVeil0.i1"
		;
connectAttr "MaterialPleuralLustreTree.o" "MaterialPleuralLustreVeil1.i1";
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreVeil2.i1";
connectAttr "MaterialPleuralLustreThreads.o1" "MaterialPleuralLustreVeil3.i1";
connectAttr "MaterialPleuralLustreIslands.o" "MaterialPleuralLustreVeil4.i1";
connectAttr "MaterialPleuralLustreAbove0.o" "MaterialPleuralLustreAbove.i1[0]";
connectAttr "MaterialPleuralLustreAbove1.o" "MaterialPleuralLustreAbove.i1[1]";
connectAttr "MaterialPleuralLustreAbove2.o" "MaterialPleuralLustreAbove.i1[2]";
connectAttr "MaterialPleuralLustreAbove3.o" "MaterialPleuralLustreAbove.i1[3]";
connectAttr "MaterialPleuralLustreAbove4.o" "MaterialPleuralLustreAbove.i1[4]";
connectAttr "MaterialPleuralLustreAbove5.o" "MaterialPleuralLustreAbove.i1[5]";
connectAttr "MaterialPleuralLustreLobularShape.ocr" "MaterialPleuralLustreAbove0.i1"
		;
connectAttr "MaterialPleuralLustreThreads.o1" "MaterialPleuralLustreAbove1.i1";
connectAttr "MaterialPleuralLustreCentral.ocr" "MaterialPleuralLustreAbove2.i1";
connectAttr "MaterialPleuralLustreFork.o" "MaterialPleuralLustreAbove3.i1";
connectAttr "MaterialPleuralLustreIslands.o" "MaterialPleuralLustreAbove4.i1";
connectAttr "MaterialPleuralLustreFlank.ocr" "MaterialPleuralLustreAbove5.i1";
connectAttr "MaterialPleuralLustreWetness0.o" "MaterialPleuralLustreWetness.i1[0]"
		;
connectAttr "MaterialPleuralLustreWetness1.o" "MaterialPleuralLustreWetness.i1[1]"
		;
connectAttr "MaterialPleuralLustreWetness2.o" "MaterialPleuralLustreWetness.i1[2]"
		;
connectAttr "MaterialPleuralLustreWetness3.o" "MaterialPleuralLustreWetness.i1[3]"
		;
connectAttr "MaterialPleuralLustreWetness4.o" "MaterialPleuralLustreWetness.i1[4]"
		;
connectAttr "MaterialPleuralLustreLobularShape.ocr" "MaterialPleuralLustreWetness0.i1"
		;
connectAttr "MaterialPleuralLustreIslets.ocr" "MaterialPleuralLustreWetness1.i1"
		;
connectAttr "MaterialPleuralLustreThreads.o1" "MaterialPleuralLustreWetness2.i1"
		;
connectAttr "MaterialPleuralLustreTree.o" "MaterialPleuralLustreWetness3.i1";
connectAttr "MaterialPleuralLustreAdherent.ocr" "MaterialPleuralLustreWetness4.i1"
		;
connectAttr "MaterialPleuralLustreVeil.o1" "MaterialPleuralLustreColourInputLimit.ipr"
		;
connectAttr "MaterialPleuralLustreAbove.o1" "MaterialPleuralLustreReliefInputLimit.ipr"
		;
connectAttr "MaterialPleuralLustreWetness.o1" "MaterialPleuralLustreFinishInputLimit.ipr"
		;
connectAttr "MaterialPleuralLustreColourInputLimit.opr" "MaterialPleuralLustreBody.v"
		;
connectAttr "MaterialPleuralLustreFinishInputLimit.opr" "MaterialPleuralLustreFinish.v"
		;
connectAttr "MaterialPleuralLustreReliefInputLimit.opr" "MaterialPleuralLustreFieldSection.v"
		;
connectAttr "MaterialPleuralLustreBody.oc" "MaterialPleuralLustre.base_color";
connectAttr "MaterialPleuralLustreFinish.ocr" "MaterialPleuralLustre.specular_roughness"
		;
connectAttr "MaterialPleuralLustreImpression.o" "MaterialPleuralLustre.n";
connectAttr "MaterialPleuralLustreBody.oc" "MaterialPleuralLustre.subsurface_color"
		;
connectAttr "MaterialPleuralLustreBody.oc" "MaterialPleuralLustre.transmission_color"
		;
connectAttr "MaterialPleuralLustreFieldSection.ocr" "MaterialPleuralLustreImpression.bv"
		;
connectAttr "MaterialPleuralLustre.out" "MaterialPleuralLustreCasting.ss";
connectAttr "MaterialPleuralLustreCouponShape.iog" "MaterialPleuralLustreCasting.dsm"
		 -na;
connectAttr "MaterialPleuralLustreCasting.msg" "materialInfo5.sg";
connectAttr "polyCube5.out" "polyBevel5.ip";
connectAttr "MaterialPleuralLustreCouponShape.wm" "polyBevel5.mp";
connectAttr "MaterialPleuralLustreFieldSection.ocr" "MaterialPleuralLustreRead.i1x"
		;
connectAttr "MaterialPleuralLustreFinish.ocr" "MaterialPleuralLustreRead.i1y";
connectAttr "MaterialCostalFaceBreadthFrame.o" "MaterialCostalFaceBreadth.uv";
connectAttr "MaterialCostalFaceBreadthFrame.ofs" "MaterialCostalFaceBreadth.fs";
connectAttr "MaterialCostalFaceLengthFrame.o" "MaterialCostalFaceLength.uv";
connectAttr "MaterialCostalFaceLengthFrame.ofs" "MaterialCostalFaceLength.fs";
connectAttr "MaterialCostalFaceLobularShapeMatrix.o" "MaterialCostalFaceLobularShape.uv"
		;
connectAttr "MaterialCostalFaceLobularShapeMatrix.ofs" "MaterialCostalFaceLobularShape.fs"
		;
connectAttr "MaterialCostalFaceFlankMatrix.o" "MaterialCostalFaceFlank.uv";
connectAttr "MaterialCostalFaceFlankMatrix.ofs" "MaterialCostalFaceFlank.fs";
connectAttr "MaterialCostalFaceIsletsMatrix.o" "MaterialCostalFaceIslets.uv";
connectAttr "MaterialCostalFaceIsletsMatrix.ofs" "MaterialCostalFaceIslets.fs";
connectAttr "MaterialCostalFaceSurfaceMatrix.o" "MaterialCostalFaceSurface.uv";
connectAttr "MaterialCostalFaceSurfaceMatrix.ofs" "MaterialCostalFaceSurface.fs"
		;
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceSpineCurveLimit.ipr"
		;
connectAttr "MaterialCostalFaceSpineCurveLimit.opr" "MaterialCostalFaceSpineCurve.v"
		;
connectAttr "MaterialCostalFaceMeander0.o" "MaterialCostalFaceMeander.i1[0]";
connectAttr "MaterialCostalFaceMeander1.o" "MaterialCostalFaceMeander.i1[1]";
connectAttr "MaterialCostalFaceSpineCurve.ocr" "MaterialCostalFaceMeander0.i1";
connectAttr "MaterialCostalFaceLobularShape.ocr" "MaterialCostalFaceMeander1.i1"
		;
connectAttr "MaterialCostalFaceMidline0.o" "MaterialCostalFaceMidline.i1[0]";
connectAttr "MaterialCostalFaceMidline1.o" "MaterialCostalFaceMidline.i1[1]";
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceMidline0.i1";
connectAttr "MaterialCostalFaceMeander.o1" "MaterialCostalFaceMidline1.i1";
connectAttr "MaterialCostalFaceFromMain0.o" "MaterialCostalFaceFromMain.i1[0]";
connectAttr "MaterialCostalFaceFromMain1.o" "MaterialCostalFaceFromMain.i1[1]";
connectAttr "MaterialCostalFaceLength.ocr" "MaterialCostalFaceFromMain0.i1";
connectAttr "MaterialCostalFaceMidline.o1" "MaterialCostalFaceFromMain1.i1";
connectAttr "MaterialCostalFaceFromMain.o1" "MaterialCostalFaceCentralLimit.ipr"
		;
connectAttr "MaterialCostalFaceCentralLimit.opr" "MaterialCostalFaceCentral.v";
connectAttr "MaterialCostalFaceOffshoot0At0.o" "MaterialCostalFaceOffshoot0At.i1[0]"
		;
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceOffshoot0At0.i1";
connectAttr "MaterialCostalFaceOffshoot0At.o1" "MaterialCostalFaceOffshoot0Fan.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0At.o1" "MaterialCostalFaceOffshoot0Fan.i2"
		;
connectAttr "MaterialCostalFaceOffshoot0Delta0.o" "MaterialCostalFaceOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot0Delta1.o" "MaterialCostalFaceOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot0At.o1" "MaterialCostalFaceOffshoot0Delta0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0Fan.o" "MaterialCostalFaceOffshoot0Delta1.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0Tangent0.o" "MaterialCostalFaceOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot0At.o1" "MaterialCostalFaceOffshoot0Tangent0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0Across0.o" "MaterialCostalFaceOffshoot0Across.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot0Across1.o" "MaterialCostalFaceOffshoot0Across.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot0Across2.o" "MaterialCostalFaceOffshoot0Across.i1[2]"
		;
connectAttr "MaterialCostalFaceFromMain.o1" "MaterialCostalFaceOffshoot0Across0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0Delta.o1" "MaterialCostalFaceOffshoot0Across1.i1"
		;
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceOffshoot0Across2.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0Across.o1" "MaterialCostalFaceOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot0TipLimit.opr" "MaterialCostalFaceOffshoot0Tip.v"
		;
connectAttr "MaterialCostalFaceOffshoot0Tangent.o1" "MaterialCostalFaceOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot0EndLimit.opr" "MaterialCostalFaceOffshoot0End.v"
		;
connectAttr "MaterialCostalFaceOffshoot0Tip.ocr" "MaterialCostalFaceOffshoot0Reach.i1"
		;
connectAttr "MaterialCostalFaceOffshoot0End.ocr" "MaterialCostalFaceOffshoot0Reach.i2"
		;
connectAttr "MaterialCostalFaceOffshoot1At0.o" "MaterialCostalFaceOffshoot1At.i1[0]"
		;
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceOffshoot1At0.i1";
connectAttr "MaterialCostalFaceOffshoot1At.o1" "MaterialCostalFaceOffshoot1Fan.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1At.o1" "MaterialCostalFaceOffshoot1Fan.i2"
		;
connectAttr "MaterialCostalFaceOffshoot1Delta0.o" "MaterialCostalFaceOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot1Delta1.o" "MaterialCostalFaceOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot1At.o1" "MaterialCostalFaceOffshoot1Delta0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1Fan.o" "MaterialCostalFaceOffshoot1Delta1.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1Tangent0.o" "MaterialCostalFaceOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot1At.o1" "MaterialCostalFaceOffshoot1Tangent0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1Across0.o" "MaterialCostalFaceOffshoot1Across.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot1Across1.o" "MaterialCostalFaceOffshoot1Across.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot1Across2.o" "MaterialCostalFaceOffshoot1Across.i1[2]"
		;
connectAttr "MaterialCostalFaceFromMain.o1" "MaterialCostalFaceOffshoot1Across0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1Delta.o1" "MaterialCostalFaceOffshoot1Across1.i1"
		;
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceOffshoot1Across2.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1Across.o1" "MaterialCostalFaceOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot1TipLimit.opr" "MaterialCostalFaceOffshoot1Tip.v"
		;
connectAttr "MaterialCostalFaceOffshoot1Tangent.o1" "MaterialCostalFaceOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot1EndLimit.opr" "MaterialCostalFaceOffshoot1End.v"
		;
connectAttr "MaterialCostalFaceOffshoot1Tip.ocr" "MaterialCostalFaceOffshoot1Reach.i1"
		;
connectAttr "MaterialCostalFaceOffshoot1End.ocr" "MaterialCostalFaceOffshoot1Reach.i2"
		;
connectAttr "MaterialCostalFaceOffshoot2At0.o" "MaterialCostalFaceOffshoot2At.i1[0]"
		;
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceOffshoot2At0.i1";
connectAttr "MaterialCostalFaceOffshoot2At.o1" "MaterialCostalFaceOffshoot2Fan.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2At.o1" "MaterialCostalFaceOffshoot2Fan.i2"
		;
connectAttr "MaterialCostalFaceOffshoot2Delta0.o" "MaterialCostalFaceOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot2Delta1.o" "MaterialCostalFaceOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot2At.o1" "MaterialCostalFaceOffshoot2Delta0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2Fan.o" "MaterialCostalFaceOffshoot2Delta1.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2Tangent0.o" "MaterialCostalFaceOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot2At.o1" "MaterialCostalFaceOffshoot2Tangent0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2Across0.o" "MaterialCostalFaceOffshoot2Across.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot2Across1.o" "MaterialCostalFaceOffshoot2Across.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot2Across2.o" "MaterialCostalFaceOffshoot2Across.i1[2]"
		;
connectAttr "MaterialCostalFaceFromMain.o1" "MaterialCostalFaceOffshoot2Across0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2Delta.o1" "MaterialCostalFaceOffshoot2Across1.i1"
		;
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceOffshoot2Across2.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2Across.o1" "MaterialCostalFaceOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot2TipLimit.opr" "MaterialCostalFaceOffshoot2Tip.v"
		;
connectAttr "MaterialCostalFaceOffshoot2Tangent.o1" "MaterialCostalFaceOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot2EndLimit.opr" "MaterialCostalFaceOffshoot2End.v"
		;
connectAttr "MaterialCostalFaceOffshoot2Tip.ocr" "MaterialCostalFaceOffshoot2Reach.i1"
		;
connectAttr "MaterialCostalFaceOffshoot2End.ocr" "MaterialCostalFaceOffshoot2Reach.i2"
		;
connectAttr "MaterialCostalFaceOffshoot3At0.o" "MaterialCostalFaceOffshoot3At.i1[0]"
		;
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceOffshoot3At0.i1";
connectAttr "MaterialCostalFaceOffshoot3At.o1" "MaterialCostalFaceOffshoot3Fan.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3At.o1" "MaterialCostalFaceOffshoot3Fan.i2"
		;
connectAttr "MaterialCostalFaceOffshoot3Delta0.o" "MaterialCostalFaceOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot3Delta1.o" "MaterialCostalFaceOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot3At.o1" "MaterialCostalFaceOffshoot3Delta0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3Fan.o" "MaterialCostalFaceOffshoot3Delta1.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3Tangent0.o" "MaterialCostalFaceOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot3At.o1" "MaterialCostalFaceOffshoot3Tangent0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3Across0.o" "MaterialCostalFaceOffshoot3Across.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot3Across1.o" "MaterialCostalFaceOffshoot3Across.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot3Across2.o" "MaterialCostalFaceOffshoot3Across.i1[2]"
		;
connectAttr "MaterialCostalFaceFromMain.o1" "MaterialCostalFaceOffshoot3Across0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3Delta.o1" "MaterialCostalFaceOffshoot3Across1.i1"
		;
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceOffshoot3Across2.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3Across.o1" "MaterialCostalFaceOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot3TipLimit.opr" "MaterialCostalFaceOffshoot3Tip.v"
		;
connectAttr "MaterialCostalFaceOffshoot3Tangent.o1" "MaterialCostalFaceOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot3EndLimit.opr" "MaterialCostalFaceOffshoot3End.v"
		;
connectAttr "MaterialCostalFaceOffshoot3Tip.ocr" "MaterialCostalFaceOffshoot3Reach.i1"
		;
connectAttr "MaterialCostalFaceOffshoot3End.ocr" "MaterialCostalFaceOffshoot3Reach.i2"
		;
connectAttr "MaterialCostalFaceOffshoot4At0.o" "MaterialCostalFaceOffshoot4At.i1[0]"
		;
connectAttr "MaterialCostalFaceBreadth.ocr" "MaterialCostalFaceOffshoot4At0.i1";
connectAttr "MaterialCostalFaceOffshoot4At.o1" "MaterialCostalFaceOffshoot4Fan.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4At.o1" "MaterialCostalFaceOffshoot4Fan.i2"
		;
connectAttr "MaterialCostalFaceOffshoot4Delta0.o" "MaterialCostalFaceOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot4Delta1.o" "MaterialCostalFaceOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot4At.o1" "MaterialCostalFaceOffshoot4Delta0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4Fan.o" "MaterialCostalFaceOffshoot4Delta1.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4Tangent0.o" "MaterialCostalFaceOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot4At.o1" "MaterialCostalFaceOffshoot4Tangent0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4Across0.o" "MaterialCostalFaceOffshoot4Across.i1[0]"
		;
connectAttr "MaterialCostalFaceOffshoot4Across1.o" "MaterialCostalFaceOffshoot4Across.i1[1]"
		;
connectAttr "MaterialCostalFaceOffshoot4Across2.o" "MaterialCostalFaceOffshoot4Across.i1[2]"
		;
connectAttr "MaterialCostalFaceFromMain.o1" "MaterialCostalFaceOffshoot4Across0.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4Delta.o1" "MaterialCostalFaceOffshoot4Across1.i1"
		;
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceOffshoot4Across2.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4Across.o1" "MaterialCostalFaceOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot4TipLimit.opr" "MaterialCostalFaceOffshoot4Tip.v"
		;
connectAttr "MaterialCostalFaceOffshoot4Tangent.o1" "MaterialCostalFaceOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialCostalFaceOffshoot4EndLimit.opr" "MaterialCostalFaceOffshoot4End.v"
		;
connectAttr "MaterialCostalFaceOffshoot4Tip.ocr" "MaterialCostalFaceOffshoot4Reach.i1"
		;
connectAttr "MaterialCostalFaceOffshoot4End.ocr" "MaterialCostalFaceOffshoot4Reach.i2"
		;
connectAttr "MaterialCostalFaceOffshoot0Reach.o" "MaterialCostalFaceFork.i[0]";
connectAttr "MaterialCostalFaceOffshoot1Reach.o" "MaterialCostalFaceFork.i[1]";
connectAttr "MaterialCostalFaceOffshoot2Reach.o" "MaterialCostalFaceFork.i[2]";
connectAttr "MaterialCostalFaceOffshoot3Reach.o" "MaterialCostalFaceFork.i[3]";
connectAttr "MaterialCostalFaceOffshoot4Reach.o" "MaterialCostalFaceFork.i[4]";
connectAttr "MaterialCostalFaceCentral.ocr" "MaterialCostalFaceTree.i[0]";
connectAttr "MaterialCostalFaceFork.o" "MaterialCostalFaceTree.i[1]";
connectAttr "MaterialCostalFaceMembraneMatrix.o" "MaterialCostalFaceMembrane.uv"
		;
connectAttr "MaterialCostalFaceMembraneMatrix.ofs" "MaterialCostalFaceMembrane.fs"
		;
connectAttr "MaterialCostalFaceThreads0.o" "MaterialCostalFaceThreads.i1[0]";
connectAttr "MaterialCostalFaceThreads1.o" "MaterialCostalFaceThreads.i1[1]";
connectAttr "MaterialCostalFaceMembrane.ocr" "MaterialCostalFaceThreads0.i1";
connectAttr "MaterialCostalFaceSurface.ocr" "MaterialCostalFaceThreads1.i1";
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceAdherentLimit.ipr";
connectAttr "MaterialCostalFaceAdherentLimit.opr" "MaterialCostalFaceAdherent.v"
		;
connectAttr "MaterialCostalFaceAdherent.ocr" "MaterialCostalFaceIslands.i1";
connectAttr "MaterialCostalFaceLobularShape.ocr" "MaterialCostalFaceIslands.i2";
connectAttr "MaterialCostalFaceVeil0.o" "MaterialCostalFaceVeil.i1[0]";
connectAttr "MaterialCostalFaceVeil1.o" "MaterialCostalFaceVeil.i1[1]";
connectAttr "MaterialCostalFaceVeil2.o" "MaterialCostalFaceVeil.i1[2]";
connectAttr "MaterialCostalFaceVeil3.o" "MaterialCostalFaceVeil.i1[3]";
connectAttr "MaterialCostalFaceVeil4.o" "MaterialCostalFaceVeil.i1[4]";
connectAttr "MaterialCostalFaceLobularShape.ocr" "MaterialCostalFaceVeil0.i1";
connectAttr "MaterialCostalFaceTree.o" "MaterialCostalFaceVeil1.i1";
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceVeil2.i1";
connectAttr "MaterialCostalFaceThreads.o1" "MaterialCostalFaceVeil3.i1";
connectAttr "MaterialCostalFaceIslands.o" "MaterialCostalFaceVeil4.i1";
connectAttr "MaterialCostalFaceAbove0.o" "MaterialCostalFaceAbove.i1[0]";
connectAttr "MaterialCostalFaceAbove1.o" "MaterialCostalFaceAbove.i1[1]";
connectAttr "MaterialCostalFaceAbove2.o" "MaterialCostalFaceAbove.i1[2]";
connectAttr "MaterialCostalFaceAbove3.o" "MaterialCostalFaceAbove.i1[3]";
connectAttr "MaterialCostalFaceAbove4.o" "MaterialCostalFaceAbove.i1[4]";
connectAttr "MaterialCostalFaceAbove5.o" "MaterialCostalFaceAbove.i1[5]";
connectAttr "MaterialCostalFaceLobularShape.ocr" "MaterialCostalFaceAbove0.i1";
connectAttr "MaterialCostalFaceThreads.o1" "MaterialCostalFaceAbove1.i1";
connectAttr "MaterialCostalFaceCentral.ocr" "MaterialCostalFaceAbove2.i1";
connectAttr "MaterialCostalFaceFork.o" "MaterialCostalFaceAbove3.i1";
connectAttr "MaterialCostalFaceIslands.o" "MaterialCostalFaceAbove4.i1";
connectAttr "MaterialCostalFaceFlank.ocr" "MaterialCostalFaceAbove5.i1";
connectAttr "MaterialCostalFaceWetness0.o" "MaterialCostalFaceWetness.i1[0]";
connectAttr "MaterialCostalFaceWetness1.o" "MaterialCostalFaceWetness.i1[1]";
connectAttr "MaterialCostalFaceWetness2.o" "MaterialCostalFaceWetness.i1[2]";
connectAttr "MaterialCostalFaceWetness3.o" "MaterialCostalFaceWetness.i1[3]";
connectAttr "MaterialCostalFaceWetness4.o" "MaterialCostalFaceWetness.i1[4]";
connectAttr "MaterialCostalFaceLobularShape.ocr" "MaterialCostalFaceWetness0.i1"
		;
connectAttr "MaterialCostalFaceIslets.ocr" "MaterialCostalFaceWetness1.i1";
connectAttr "MaterialCostalFaceThreads.o1" "MaterialCostalFaceWetness2.i1";
connectAttr "MaterialCostalFaceTree.o" "MaterialCostalFaceWetness3.i1";
connectAttr "MaterialCostalFaceAdherent.ocr" "MaterialCostalFaceWetness4.i1";
connectAttr "MaterialCostalFaceVeil.o1" "MaterialCostalFaceColourInputLimit.ipr"
		;
connectAttr "MaterialCostalFaceAbove.o1" "MaterialCostalFaceReliefInputLimit.ipr"
		;
connectAttr "MaterialCostalFaceWetness.o1" "MaterialCostalFaceFinishInputLimit.ipr"
		;
connectAttr "MaterialCostalFaceColourInputLimit.opr" "MaterialCostalFaceBody.v";
connectAttr "MaterialCostalFaceFinishInputLimit.opr" "MaterialCostalFaceFinish.v"
		;
connectAttr "MaterialCostalFaceReliefInputLimit.opr" "MaterialCostalFaceFieldSection.v"
		;
connectAttr "MaterialCostalFaceBody.oc" "MaterialCostalFace.base_color";
connectAttr "MaterialCostalFaceFinish.ocr" "MaterialCostalFace.specular_roughness"
		;
connectAttr "MaterialCostalFaceImpression.o" "MaterialCostalFace.n";
connectAttr "MaterialCostalFaceBody.oc" "MaterialCostalFace.subsurface_color";
connectAttr "MaterialCostalFaceBody.oc" "MaterialCostalFace.transmission_color";
connectAttr "MaterialCostalFaceFieldSection.ocr" "MaterialCostalFaceImpression.bv"
		;
connectAttr "MaterialCostalFace.out" "MaterialCostalFaceCasting.ss";
connectAttr "MaterialCostalFaceCouponShape.iog" "MaterialCostalFaceCasting.dsm" 
		-na;
connectAttr "MaterialCostalFaceCasting.msg" "materialInfo6.sg";
connectAttr "polyCube6.out" "polyBevel6.ip";
connectAttr "MaterialCostalFaceCouponShape.wm" "polyBevel6.mp";
connectAttr "MaterialCostalFaceFieldSection.ocr" "MaterialCostalFaceRead.i1x";
connectAttr "MaterialCostalFaceFinish.ocr" "MaterialCostalFaceRead.i1y";
connectAttr "MaterialAlveolarCutBreadthFrame.o" "MaterialAlveolarCutBreadth.uv";
connectAttr "MaterialAlveolarCutBreadthFrame.ofs" "MaterialAlveolarCutBreadth.fs"
		;
connectAttr "MaterialAlveolarCutLengthFrame.o" "MaterialAlveolarCutLength.uv";
connectAttr "MaterialAlveolarCutLengthFrame.ofs" "MaterialAlveolarCutLength.fs";
connectAttr "MaterialAlveolarCutLobularShapeMatrix.o" "MaterialAlveolarCutLobularShape.uv"
		;
connectAttr "MaterialAlveolarCutLobularShapeMatrix.ofs" "MaterialAlveolarCutLobularShape.fs"
		;
connectAttr "MaterialAlveolarCutFlankMatrix.o" "MaterialAlveolarCutFlank.uv";
connectAttr "MaterialAlveolarCutFlankMatrix.ofs" "MaterialAlveolarCutFlank.fs";
connectAttr "MaterialAlveolarCutIsletsMatrix.o" "MaterialAlveolarCutIslets.uv";
connectAttr "MaterialAlveolarCutIsletsMatrix.ofs" "MaterialAlveolarCutIslets.fs"
		;
connectAttr "MaterialAlveolarCutSurfaceMatrix.o" "MaterialAlveolarCutSurface.uv"
		;
connectAttr "MaterialAlveolarCutSurfaceMatrix.ofs" "MaterialAlveolarCutSurface.fs"
		;
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutSpineCurveLimit.ipr"
		;
connectAttr "MaterialAlveolarCutSpineCurveLimit.opr" "MaterialAlveolarCutSpineCurve.v"
		;
connectAttr "MaterialAlveolarCutMeander0.o" "MaterialAlveolarCutMeander.i1[0]";
connectAttr "MaterialAlveolarCutMeander1.o" "MaterialAlveolarCutMeander.i1[1]";
connectAttr "MaterialAlveolarCutSpineCurve.ocr" "MaterialAlveolarCutMeander0.i1"
		;
connectAttr "MaterialAlveolarCutLobularShape.ocr" "MaterialAlveolarCutMeander1.i1"
		;
connectAttr "MaterialAlveolarCutMidline0.o" "MaterialAlveolarCutMidline.i1[0]";
connectAttr "MaterialAlveolarCutMidline1.o" "MaterialAlveolarCutMidline.i1[1]";
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutMidline0.i1";
connectAttr "MaterialAlveolarCutMeander.o1" "MaterialAlveolarCutMidline1.i1";
connectAttr "MaterialAlveolarCutFromMain0.o" "MaterialAlveolarCutFromMain.i1[0]"
		;
connectAttr "MaterialAlveolarCutFromMain1.o" "MaterialAlveolarCutFromMain.i1[1]"
		;
connectAttr "MaterialAlveolarCutLength.ocr" "MaterialAlveolarCutFromMain0.i1";
connectAttr "MaterialAlveolarCutMidline.o1" "MaterialAlveolarCutFromMain1.i1";
connectAttr "MaterialAlveolarCutFromMain.o1" "MaterialAlveolarCutCentralLimit.ipr"
		;
connectAttr "MaterialAlveolarCutCentralLimit.opr" "MaterialAlveolarCutCentral.v"
		;
connectAttr "MaterialAlveolarCutOffshoot0At0.o" "MaterialAlveolarCutOffshoot0At.i1[0]"
		;
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutOffshoot0At0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0At.o1" "MaterialAlveolarCutOffshoot0Fan.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0At.o1" "MaterialAlveolarCutOffshoot0Fan.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot0Delta0.o" "MaterialAlveolarCutOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot0Delta1.o" "MaterialAlveolarCutOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot0At.o1" "MaterialAlveolarCutOffshoot0Delta0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0Fan.o" "MaterialAlveolarCutOffshoot0Delta1.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0Tangent0.o" "MaterialAlveolarCutOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot0At.o1" "MaterialAlveolarCutOffshoot0Tangent0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0Across0.o" "MaterialAlveolarCutOffshoot0Across.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot0Across1.o" "MaterialAlveolarCutOffshoot0Across.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot0Across2.o" "MaterialAlveolarCutOffshoot0Across.i1[2]"
		;
connectAttr "MaterialAlveolarCutFromMain.o1" "MaterialAlveolarCutOffshoot0Across0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0Delta.o1" "MaterialAlveolarCutOffshoot0Across1.i1"
		;
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutOffshoot0Across2.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0Across.o1" "MaterialAlveolarCutOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot0TipLimit.opr" "MaterialAlveolarCutOffshoot0Tip.v"
		;
connectAttr "MaterialAlveolarCutOffshoot0Tangent.o1" "MaterialAlveolarCutOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot0EndLimit.opr" "MaterialAlveolarCutOffshoot0End.v"
		;
connectAttr "MaterialAlveolarCutOffshoot0Tip.ocr" "MaterialAlveolarCutOffshoot0Reach.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot0End.ocr" "MaterialAlveolarCutOffshoot0Reach.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot1At0.o" "MaterialAlveolarCutOffshoot1At.i1[0]"
		;
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutOffshoot1At0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1At.o1" "MaterialAlveolarCutOffshoot1Fan.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1At.o1" "MaterialAlveolarCutOffshoot1Fan.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot1Delta0.o" "MaterialAlveolarCutOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot1Delta1.o" "MaterialAlveolarCutOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot1At.o1" "MaterialAlveolarCutOffshoot1Delta0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1Fan.o" "MaterialAlveolarCutOffshoot1Delta1.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1Tangent0.o" "MaterialAlveolarCutOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot1At.o1" "MaterialAlveolarCutOffshoot1Tangent0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1Across0.o" "MaterialAlveolarCutOffshoot1Across.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot1Across1.o" "MaterialAlveolarCutOffshoot1Across.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot1Across2.o" "MaterialAlveolarCutOffshoot1Across.i1[2]"
		;
connectAttr "MaterialAlveolarCutFromMain.o1" "MaterialAlveolarCutOffshoot1Across0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1Delta.o1" "MaterialAlveolarCutOffshoot1Across1.i1"
		;
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutOffshoot1Across2.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1Across.o1" "MaterialAlveolarCutOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot1TipLimit.opr" "MaterialAlveolarCutOffshoot1Tip.v"
		;
connectAttr "MaterialAlveolarCutOffshoot1Tangent.o1" "MaterialAlveolarCutOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot1EndLimit.opr" "MaterialAlveolarCutOffshoot1End.v"
		;
connectAttr "MaterialAlveolarCutOffshoot1Tip.ocr" "MaterialAlveolarCutOffshoot1Reach.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot1End.ocr" "MaterialAlveolarCutOffshoot1Reach.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot2At0.o" "MaterialAlveolarCutOffshoot2At.i1[0]"
		;
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutOffshoot2At0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2At.o1" "MaterialAlveolarCutOffshoot2Fan.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2At.o1" "MaterialAlveolarCutOffshoot2Fan.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot2Delta0.o" "MaterialAlveolarCutOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot2Delta1.o" "MaterialAlveolarCutOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot2At.o1" "MaterialAlveolarCutOffshoot2Delta0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2Fan.o" "MaterialAlveolarCutOffshoot2Delta1.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2Tangent0.o" "MaterialAlveolarCutOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot2At.o1" "MaterialAlveolarCutOffshoot2Tangent0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2Across0.o" "MaterialAlveolarCutOffshoot2Across.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot2Across1.o" "MaterialAlveolarCutOffshoot2Across.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot2Across2.o" "MaterialAlveolarCutOffshoot2Across.i1[2]"
		;
connectAttr "MaterialAlveolarCutFromMain.o1" "MaterialAlveolarCutOffshoot2Across0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2Delta.o1" "MaterialAlveolarCutOffshoot2Across1.i1"
		;
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutOffshoot2Across2.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2Across.o1" "MaterialAlveolarCutOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot2TipLimit.opr" "MaterialAlveolarCutOffshoot2Tip.v"
		;
connectAttr "MaterialAlveolarCutOffshoot2Tangent.o1" "MaterialAlveolarCutOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot2EndLimit.opr" "MaterialAlveolarCutOffshoot2End.v"
		;
connectAttr "MaterialAlveolarCutOffshoot2Tip.ocr" "MaterialAlveolarCutOffshoot2Reach.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot2End.ocr" "MaterialAlveolarCutOffshoot2Reach.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot3At0.o" "MaterialAlveolarCutOffshoot3At.i1[0]"
		;
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutOffshoot3At0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3At.o1" "MaterialAlveolarCutOffshoot3Fan.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3At.o1" "MaterialAlveolarCutOffshoot3Fan.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot3Delta0.o" "MaterialAlveolarCutOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot3Delta1.o" "MaterialAlveolarCutOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot3At.o1" "MaterialAlveolarCutOffshoot3Delta0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3Fan.o" "MaterialAlveolarCutOffshoot3Delta1.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3Tangent0.o" "MaterialAlveolarCutOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot3At.o1" "MaterialAlveolarCutOffshoot3Tangent0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3Across0.o" "MaterialAlveolarCutOffshoot3Across.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot3Across1.o" "MaterialAlveolarCutOffshoot3Across.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot3Across2.o" "MaterialAlveolarCutOffshoot3Across.i1[2]"
		;
connectAttr "MaterialAlveolarCutFromMain.o1" "MaterialAlveolarCutOffshoot3Across0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3Delta.o1" "MaterialAlveolarCutOffshoot3Across1.i1"
		;
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutOffshoot3Across2.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3Across.o1" "MaterialAlveolarCutOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot3TipLimit.opr" "MaterialAlveolarCutOffshoot3Tip.v"
		;
connectAttr "MaterialAlveolarCutOffshoot3Tangent.o1" "MaterialAlveolarCutOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot3EndLimit.opr" "MaterialAlveolarCutOffshoot3End.v"
		;
connectAttr "MaterialAlveolarCutOffshoot3Tip.ocr" "MaterialAlveolarCutOffshoot3Reach.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot3End.ocr" "MaterialAlveolarCutOffshoot3Reach.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot4At0.o" "MaterialAlveolarCutOffshoot4At.i1[0]"
		;
connectAttr "MaterialAlveolarCutBreadth.ocr" "MaterialAlveolarCutOffshoot4At0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4At.o1" "MaterialAlveolarCutOffshoot4Fan.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4At.o1" "MaterialAlveolarCutOffshoot4Fan.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot4Delta0.o" "MaterialAlveolarCutOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot4Delta1.o" "MaterialAlveolarCutOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot4At.o1" "MaterialAlveolarCutOffshoot4Delta0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4Fan.o" "MaterialAlveolarCutOffshoot4Delta1.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4Tangent0.o" "MaterialAlveolarCutOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot4At.o1" "MaterialAlveolarCutOffshoot4Tangent0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4Across0.o" "MaterialAlveolarCutOffshoot4Across.i1[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot4Across1.o" "MaterialAlveolarCutOffshoot4Across.i1[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot4Across2.o" "MaterialAlveolarCutOffshoot4Across.i1[2]"
		;
connectAttr "MaterialAlveolarCutFromMain.o1" "MaterialAlveolarCutOffshoot4Across0.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4Delta.o1" "MaterialAlveolarCutOffshoot4Across1.i1"
		;
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutOffshoot4Across2.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4Across.o1" "MaterialAlveolarCutOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot4TipLimit.opr" "MaterialAlveolarCutOffshoot4Tip.v"
		;
connectAttr "MaterialAlveolarCutOffshoot4Tangent.o1" "MaterialAlveolarCutOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialAlveolarCutOffshoot4EndLimit.opr" "MaterialAlveolarCutOffshoot4End.v"
		;
connectAttr "MaterialAlveolarCutOffshoot4Tip.ocr" "MaterialAlveolarCutOffshoot4Reach.i1"
		;
connectAttr "MaterialAlveolarCutOffshoot4End.ocr" "MaterialAlveolarCutOffshoot4Reach.i2"
		;
connectAttr "MaterialAlveolarCutOffshoot0Reach.o" "MaterialAlveolarCutFork.i[0]"
		;
connectAttr "MaterialAlveolarCutOffshoot1Reach.o" "MaterialAlveolarCutFork.i[1]"
		;
connectAttr "MaterialAlveolarCutOffshoot2Reach.o" "MaterialAlveolarCutFork.i[2]"
		;
connectAttr "MaterialAlveolarCutOffshoot3Reach.o" "MaterialAlveolarCutFork.i[3]"
		;
connectAttr "MaterialAlveolarCutOffshoot4Reach.o" "MaterialAlveolarCutFork.i[4]"
		;
connectAttr "MaterialAlveolarCutCentral.ocr" "MaterialAlveolarCutTree.i[0]";
connectAttr "MaterialAlveolarCutFork.o" "MaterialAlveolarCutTree.i[1]";
connectAttr "MaterialAlveolarCutMembraneMatrix.o" "MaterialAlveolarCutMembrane.uv"
		;
connectAttr "MaterialAlveolarCutMembraneMatrix.ofs" "MaterialAlveolarCutMembrane.fs"
		;
connectAttr "MaterialAlveolarCutThreads0.o" "MaterialAlveolarCutThreads.i1[0]";
connectAttr "MaterialAlveolarCutThreads1.o" "MaterialAlveolarCutThreads.i1[1]";
connectAttr "MaterialAlveolarCutMembrane.ocr" "MaterialAlveolarCutThreads0.i1";
connectAttr "MaterialAlveolarCutSurface.ocr" "MaterialAlveolarCutThreads1.i1";
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutAdherentLimit.ipr"
		;
connectAttr "MaterialAlveolarCutAdherentLimit.opr" "MaterialAlveolarCutAdherent.v"
		;
connectAttr "MaterialAlveolarCutAdherent.ocr" "MaterialAlveolarCutIslands.i1";
connectAttr "MaterialAlveolarCutLobularShape.ocr" "MaterialAlveolarCutIslands.i2"
		;
connectAttr "MaterialAlveolarCutIslets.ocr" "MaterialAlveolarCutAirPocketsLimit.ipr"
		;
connectAttr "MaterialAlveolarCutAirPocketsLimit.opr" "MaterialAlveolarCutAirPockets.v"
		;
connectAttr "MaterialAlveolarCutOpen0.o" "MaterialAlveolarCutOpen.i1[0]";
connectAttr "MaterialAlveolarCutOpen1.o" "MaterialAlveolarCutOpen.i1[1]";
connectAttr "MaterialAlveolarCutOpen2.o" "MaterialAlveolarCutOpen.i1[2]";
connectAttr "MaterialAlveolarCutAirPockets.ocr" "MaterialAlveolarCutOpen0.i1";
connectAttr "MaterialAlveolarCutThreads.o1" "MaterialAlveolarCutOpen1.i1";
connectAttr "MaterialAlveolarCutFlank.ocr" "MaterialAlveolarCutOpen2.i1";
connectAttr "MaterialAlveolarCutBags0.o" "MaterialAlveolarCutBags.i1[0]";
connectAttr "MaterialAlveolarCutBags1.o" "MaterialAlveolarCutBags.i1[1]";
connectAttr "MaterialAlveolarCutBags2.o" "MaterialAlveolarCutBags.i1[2]";
connectAttr "MaterialAlveolarCutOpen.o1" "MaterialAlveolarCutBags0.i1";
connectAttr "MaterialAlveolarCutCentral.ocr" "MaterialAlveolarCutBags1.i1";
connectAttr "MaterialAlveolarCutLobularShape.ocr" "MaterialAlveolarCutBags2.i1";
connectAttr "MaterialAlveolarCutShadows0.o" "MaterialAlveolarCutShadows.i1[0]";
connectAttr "MaterialAlveolarCutShadows1.o" "MaterialAlveolarCutShadows.i1[1]";
connectAttr "MaterialAlveolarCutShadows2.o" "MaterialAlveolarCutShadows.i1[2]";
connectAttr "MaterialAlveolarCutShadows3.o" "MaterialAlveolarCutShadows.i1[3]";
connectAttr "MaterialAlveolarCutLobularShape.ocr" "MaterialAlveolarCutShadows0.i1"
		;
connectAttr "MaterialAlveolarCutOpen.o1" "MaterialAlveolarCutShadows1.i1";
connectAttr "MaterialAlveolarCutTree.o" "MaterialAlveolarCutShadows2.i1";
connectAttr "MaterialAlveolarCutIslands.o" "MaterialAlveolarCutShadows3.i1";
connectAttr "MaterialAlveolarCutWetness0.o" "MaterialAlveolarCutWetness.i1[0]";
connectAttr "MaterialAlveolarCutWetness1.o" "MaterialAlveolarCutWetness.i1[1]";
connectAttr "MaterialAlveolarCutWetness2.o" "MaterialAlveolarCutWetness.i1[2]";
connectAttr "MaterialAlveolarCutWetness3.o" "MaterialAlveolarCutWetness.i1[3]";
connectAttr "MaterialAlveolarCutWetness4.o" "MaterialAlveolarCutWetness.i1[4]";
connectAttr "MaterialAlveolarCutLobularShape.ocr" "MaterialAlveolarCutWetness0.i1"
		;
connectAttr "MaterialAlveolarCutIslets.ocr" "MaterialAlveolarCutWetness1.i1";
connectAttr "MaterialAlveolarCutThreads.o1" "MaterialAlveolarCutWetness2.i1";
connectAttr "MaterialAlveolarCutTree.o" "MaterialAlveolarCutWetness3.i1";
connectAttr "MaterialAlveolarCutAdherent.ocr" "MaterialAlveolarCutWetness4.i1";
connectAttr "MaterialAlveolarCutShadows.o1" "MaterialAlveolarCutColourInputLimit.ipr"
		;
connectAttr "MaterialAlveolarCutBags.o1" "MaterialAlveolarCutReliefInputLimit.ipr"
		;
connectAttr "MaterialAlveolarCutWetness.o1" "MaterialAlveolarCutFinishInputLimit.ipr"
		;
connectAttr "MaterialAlveolarCutColourInputLimit.opr" "MaterialAlveolarCutBody.v"
		;
connectAttr "MaterialAlveolarCutFinishInputLimit.opr" "MaterialAlveolarCutFinish.v"
		;
connectAttr "MaterialAlveolarCutReliefInputLimit.opr" "MaterialAlveolarCutFieldSection.v"
		;
connectAttr "MaterialAlveolarCutBody.oc" "MaterialAlveolarCut.base_color";
connectAttr "MaterialAlveolarCutFinish.ocr" "MaterialAlveolarCut.specular_roughness"
		;
connectAttr "MaterialAlveolarCutImpression.o" "MaterialAlveolarCut.n";
connectAttr "MaterialAlveolarCutBody.oc" "MaterialAlveolarCut.subsurface_color";
connectAttr "MaterialAlveolarCutFieldSection.ocr" "MaterialAlveolarCutImpression.bv"
		;
connectAttr "MaterialAlveolarCut.out" "MaterialAlveolarCutCasting.ss";
connectAttr "MaterialAlveolarCutCouponShape.iog" "MaterialAlveolarCutCasting.dsm"
		 -na;
connectAttr "MaterialAlveolarCutCasting.msg" "materialInfo7.sg";
connectAttr "polyCube7.out" "polyBevel7.ip";
connectAttr "MaterialAlveolarCutCouponShape.wm" "polyBevel7.mp";
connectAttr "MaterialAlveolarCutFieldSection.ocr" "MaterialAlveolarCutRead.i1x";
connectAttr "MaterialAlveolarCutFinish.ocr" "MaterialAlveolarCutRead.i1y";
connectAttr "MaterialPortalVeilBreadthFrame.o" "MaterialPortalVeilBreadth.uv";
connectAttr "MaterialPortalVeilBreadthFrame.ofs" "MaterialPortalVeilBreadth.fs";
connectAttr "MaterialPortalVeilLengthFrame.o" "MaterialPortalVeilLength.uv";
connectAttr "MaterialPortalVeilLengthFrame.ofs" "MaterialPortalVeilLength.fs";
connectAttr "MaterialPortalVeilLobularShapeMatrix.o" "MaterialPortalVeilLobularShape.uv"
		;
connectAttr "MaterialPortalVeilLobularShapeMatrix.ofs" "MaterialPortalVeilLobularShape.fs"
		;
connectAttr "MaterialPortalVeilFlankMatrix.o" "MaterialPortalVeilFlank.uv";
connectAttr "MaterialPortalVeilFlankMatrix.ofs" "MaterialPortalVeilFlank.fs";
connectAttr "MaterialPortalVeilIsletsMatrix.o" "MaterialPortalVeilIslets.uv";
connectAttr "MaterialPortalVeilIsletsMatrix.ofs" "MaterialPortalVeilIslets.fs";
connectAttr "MaterialPortalVeilSurfaceMatrix.o" "MaterialPortalVeilSurface.uv";
connectAttr "MaterialPortalVeilSurfaceMatrix.ofs" "MaterialPortalVeilSurface.fs"
		;
connectAttr "MaterialPortalVeilLength.ocr" "MaterialPortalVeilSpineCurveLimit.ipr"
		;
connectAttr "MaterialPortalVeilSpineCurveLimit.opr" "MaterialPortalVeilSpineCurve.v"
		;
connectAttr "MaterialPortalVeilMeander0.o" "MaterialPortalVeilMeander.i1[0]";
connectAttr "MaterialPortalVeilMeander1.o" "MaterialPortalVeilMeander.i1[1]";
connectAttr "MaterialPortalVeilSpineCurve.ocr" "MaterialPortalVeilMeander0.i1";
connectAttr "MaterialPortalVeilLobularShape.ocr" "MaterialPortalVeilMeander1.i1"
		;
connectAttr "MaterialPortalVeilMidline0.o" "MaterialPortalVeilMidline.i1[0]";
connectAttr "MaterialPortalVeilMidline1.o" "MaterialPortalVeilMidline.i1[1]";
connectAttr "MaterialPortalVeilLength.ocr" "MaterialPortalVeilMidline0.i1";
connectAttr "MaterialPortalVeilMeander.o1" "MaterialPortalVeilMidline1.i1";
connectAttr "MaterialPortalVeilFromMain0.o" "MaterialPortalVeilFromMain.i1[0]";
connectAttr "MaterialPortalVeilFromMain1.o" "MaterialPortalVeilFromMain.i1[1]";
connectAttr "MaterialPortalVeilBreadth.ocr" "MaterialPortalVeilFromMain0.i1";
connectAttr "MaterialPortalVeilMidline.o1" "MaterialPortalVeilFromMain1.i1";
connectAttr "MaterialPortalVeilFromMain.o1" "MaterialPortalVeilCentralLimit.ipr"
		;
connectAttr "MaterialPortalVeilCentralLimit.opr" "MaterialPortalVeilCentral.v";
connectAttr "MaterialPortalVeilOffshoot0At0.o" "MaterialPortalVeilOffshoot0At.i1[0]"
		;
connectAttr "MaterialPortalVeilLength.ocr" "MaterialPortalVeilOffshoot0At0.i1";
connectAttr "MaterialPortalVeilOffshoot0At.o1" "MaterialPortalVeilOffshoot0Fan.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0At.o1" "MaterialPortalVeilOffshoot0Fan.i2"
		;
connectAttr "MaterialPortalVeilOffshoot0Delta0.o" "MaterialPortalVeilOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot0Delta1.o" "MaterialPortalVeilOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot0At.o1" "MaterialPortalVeilOffshoot0Delta0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0Fan.o" "MaterialPortalVeilOffshoot0Delta1.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0Tangent0.o" "MaterialPortalVeilOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot0At.o1" "MaterialPortalVeilOffshoot0Tangent0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0Across0.o" "MaterialPortalVeilOffshoot0Across.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot0Across1.o" "MaterialPortalVeilOffshoot0Across.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot0Across2.o" "MaterialPortalVeilOffshoot0Across.i1[2]"
		;
connectAttr "MaterialPortalVeilFromMain.o1" "MaterialPortalVeilOffshoot0Across0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0Delta.o1" "MaterialPortalVeilOffshoot0Across1.i1"
		;
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilOffshoot0Across2.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0Across.o1" "MaterialPortalVeilOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot0TipLimit.opr" "MaterialPortalVeilOffshoot0Tip.v"
		;
connectAttr "MaterialPortalVeilOffshoot0Tangent.o1" "MaterialPortalVeilOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot0EndLimit.opr" "MaterialPortalVeilOffshoot0End.v"
		;
connectAttr "MaterialPortalVeilOffshoot0Tip.ocr" "MaterialPortalVeilOffshoot0Reach.i1"
		;
connectAttr "MaterialPortalVeilOffshoot0End.ocr" "MaterialPortalVeilOffshoot0Reach.i2"
		;
connectAttr "MaterialPortalVeilOffshoot1At0.o" "MaterialPortalVeilOffshoot1At.i1[0]"
		;
connectAttr "MaterialPortalVeilLength.ocr" "MaterialPortalVeilOffshoot1At0.i1";
connectAttr "MaterialPortalVeilOffshoot1At.o1" "MaterialPortalVeilOffshoot1Fan.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1At.o1" "MaterialPortalVeilOffshoot1Fan.i2"
		;
connectAttr "MaterialPortalVeilOffshoot1Delta0.o" "MaterialPortalVeilOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot1Delta1.o" "MaterialPortalVeilOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot1At.o1" "MaterialPortalVeilOffshoot1Delta0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1Fan.o" "MaterialPortalVeilOffshoot1Delta1.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1Tangent0.o" "MaterialPortalVeilOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot1At.o1" "MaterialPortalVeilOffshoot1Tangent0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1Across0.o" "MaterialPortalVeilOffshoot1Across.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot1Across1.o" "MaterialPortalVeilOffshoot1Across.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot1Across2.o" "MaterialPortalVeilOffshoot1Across.i1[2]"
		;
connectAttr "MaterialPortalVeilFromMain.o1" "MaterialPortalVeilOffshoot1Across0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1Delta.o1" "MaterialPortalVeilOffshoot1Across1.i1"
		;
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilOffshoot1Across2.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1Across.o1" "MaterialPortalVeilOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot1TipLimit.opr" "MaterialPortalVeilOffshoot1Tip.v"
		;
connectAttr "MaterialPortalVeilOffshoot1Tangent.o1" "MaterialPortalVeilOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot1EndLimit.opr" "MaterialPortalVeilOffshoot1End.v"
		;
connectAttr "MaterialPortalVeilOffshoot1Tip.ocr" "MaterialPortalVeilOffshoot1Reach.i1"
		;
connectAttr "MaterialPortalVeilOffshoot1End.ocr" "MaterialPortalVeilOffshoot1Reach.i2"
		;
connectAttr "MaterialPortalVeilOffshoot2At0.o" "MaterialPortalVeilOffshoot2At.i1[0]"
		;
connectAttr "MaterialPortalVeilLength.ocr" "MaterialPortalVeilOffshoot2At0.i1";
connectAttr "MaterialPortalVeilOffshoot2At.o1" "MaterialPortalVeilOffshoot2Fan.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2At.o1" "MaterialPortalVeilOffshoot2Fan.i2"
		;
connectAttr "MaterialPortalVeilOffshoot2Delta0.o" "MaterialPortalVeilOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot2Delta1.o" "MaterialPortalVeilOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot2At.o1" "MaterialPortalVeilOffshoot2Delta0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2Fan.o" "MaterialPortalVeilOffshoot2Delta1.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2Tangent0.o" "MaterialPortalVeilOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot2At.o1" "MaterialPortalVeilOffshoot2Tangent0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2Across0.o" "MaterialPortalVeilOffshoot2Across.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot2Across1.o" "MaterialPortalVeilOffshoot2Across.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot2Across2.o" "MaterialPortalVeilOffshoot2Across.i1[2]"
		;
connectAttr "MaterialPortalVeilFromMain.o1" "MaterialPortalVeilOffshoot2Across0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2Delta.o1" "MaterialPortalVeilOffshoot2Across1.i1"
		;
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilOffshoot2Across2.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2Across.o1" "MaterialPortalVeilOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot2TipLimit.opr" "MaterialPortalVeilOffshoot2Tip.v"
		;
connectAttr "MaterialPortalVeilOffshoot2Tangent.o1" "MaterialPortalVeilOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot2EndLimit.opr" "MaterialPortalVeilOffshoot2End.v"
		;
connectAttr "MaterialPortalVeilOffshoot2Tip.ocr" "MaterialPortalVeilOffshoot2Reach.i1"
		;
connectAttr "MaterialPortalVeilOffshoot2End.ocr" "MaterialPortalVeilOffshoot2Reach.i2"
		;
connectAttr "MaterialPortalVeilOffshoot3At0.o" "MaterialPortalVeilOffshoot3At.i1[0]"
		;
connectAttr "MaterialPortalVeilLength.ocr" "MaterialPortalVeilOffshoot3At0.i1";
connectAttr "MaterialPortalVeilOffshoot3At.o1" "MaterialPortalVeilOffshoot3Fan.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3At.o1" "MaterialPortalVeilOffshoot3Fan.i2"
		;
connectAttr "MaterialPortalVeilOffshoot3Delta0.o" "MaterialPortalVeilOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot3Delta1.o" "MaterialPortalVeilOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot3At.o1" "MaterialPortalVeilOffshoot3Delta0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3Fan.o" "MaterialPortalVeilOffshoot3Delta1.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3Tangent0.o" "MaterialPortalVeilOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot3At.o1" "MaterialPortalVeilOffshoot3Tangent0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3Across0.o" "MaterialPortalVeilOffshoot3Across.i1[0]"
		;
connectAttr "MaterialPortalVeilOffshoot3Across1.o" "MaterialPortalVeilOffshoot3Across.i1[1]"
		;
connectAttr "MaterialPortalVeilOffshoot3Across2.o" "MaterialPortalVeilOffshoot3Across.i1[2]"
		;
connectAttr "MaterialPortalVeilFromMain.o1" "MaterialPortalVeilOffshoot3Across0.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3Delta.o1" "MaterialPortalVeilOffshoot3Across1.i1"
		;
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilOffshoot3Across2.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3Across.o1" "MaterialPortalVeilOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot3TipLimit.opr" "MaterialPortalVeilOffshoot3Tip.v"
		;
connectAttr "MaterialPortalVeilOffshoot3Tangent.o1" "MaterialPortalVeilOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialPortalVeilOffshoot3EndLimit.opr" "MaterialPortalVeilOffshoot3End.v"
		;
connectAttr "MaterialPortalVeilOffshoot3Tip.ocr" "MaterialPortalVeilOffshoot3Reach.i1"
		;
connectAttr "MaterialPortalVeilOffshoot3End.ocr" "MaterialPortalVeilOffshoot3Reach.i2"
		;
connectAttr "MaterialPortalVeilOffshoot0Reach.o" "MaterialPortalVeilFork.i[0]";
connectAttr "MaterialPortalVeilOffshoot1Reach.o" "MaterialPortalVeilFork.i[1]";
connectAttr "MaterialPortalVeilOffshoot2Reach.o" "MaterialPortalVeilFork.i[2]";
connectAttr "MaterialPortalVeilOffshoot3Reach.o" "MaterialPortalVeilFork.i[3]";
connectAttr "MaterialPortalVeilCentral.ocr" "MaterialPortalVeilTree.i[0]";
connectAttr "MaterialPortalVeilFork.o" "MaterialPortalVeilTree.i[1]";
connectAttr "MaterialPortalVeilMembraneMatrix.o" "MaterialPortalVeilMembrane.uv"
		;
connectAttr "MaterialPortalVeilMembraneMatrix.ofs" "MaterialPortalVeilMembrane.fs"
		;
connectAttr "MaterialPortalVeilThreads0.o" "MaterialPortalVeilThreads.i1[0]";
connectAttr "MaterialPortalVeilThreads1.o" "MaterialPortalVeilThreads.i1[1]";
connectAttr "MaterialPortalVeilMembrane.ocr" "MaterialPortalVeilThreads0.i1";
connectAttr "MaterialPortalVeilSurface.ocr" "MaterialPortalVeilThreads1.i1";
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilAdherentLimit.ipr";
connectAttr "MaterialPortalVeilAdherentLimit.opr" "MaterialPortalVeilAdherent.v"
		;
connectAttr "MaterialPortalVeilAdherent.ocr" "MaterialPortalVeilIslands.i1";
connectAttr "MaterialPortalVeilLobularShape.ocr" "MaterialPortalVeilIslands.i2";
connectAttr "MaterialPortalVeilVeil0.o" "MaterialPortalVeilVeil.i1[0]";
connectAttr "MaterialPortalVeilVeil1.o" "MaterialPortalVeilVeil.i1[1]";
connectAttr "MaterialPortalVeilVeil2.o" "MaterialPortalVeilVeil.i1[2]";
connectAttr "MaterialPortalVeilVeil3.o" "MaterialPortalVeilVeil.i1[3]";
connectAttr "MaterialPortalVeilVeil4.o" "MaterialPortalVeilVeil.i1[4]";
connectAttr "MaterialPortalVeilLobularShape.ocr" "MaterialPortalVeilVeil0.i1";
connectAttr "MaterialPortalVeilTree.o" "MaterialPortalVeilVeil1.i1";
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilVeil2.i1";
connectAttr "MaterialPortalVeilThreads.o1" "MaterialPortalVeilVeil3.i1";
connectAttr "MaterialPortalVeilIslands.o" "MaterialPortalVeilVeil4.i1";
connectAttr "MaterialPortalVeilAbove0.o" "MaterialPortalVeilAbove.i1[0]";
connectAttr "MaterialPortalVeilAbove1.o" "MaterialPortalVeilAbove.i1[1]";
connectAttr "MaterialPortalVeilAbove2.o" "MaterialPortalVeilAbove.i1[2]";
connectAttr "MaterialPortalVeilAbove3.o" "MaterialPortalVeilAbove.i1[3]";
connectAttr "MaterialPortalVeilAbove4.o" "MaterialPortalVeilAbove.i1[4]";
connectAttr "MaterialPortalVeilAbove5.o" "MaterialPortalVeilAbove.i1[5]";
connectAttr "MaterialPortalVeilLobularShape.ocr" "MaterialPortalVeilAbove0.i1";
connectAttr "MaterialPortalVeilThreads.o1" "MaterialPortalVeilAbove1.i1";
connectAttr "MaterialPortalVeilCentral.ocr" "MaterialPortalVeilAbove2.i1";
connectAttr "MaterialPortalVeilFork.o" "MaterialPortalVeilAbove3.i1";
connectAttr "MaterialPortalVeilIslands.o" "MaterialPortalVeilAbove4.i1";
connectAttr "MaterialPortalVeilFlank.ocr" "MaterialPortalVeilAbove5.i1";
connectAttr "MaterialPortalVeilWetness0.o" "MaterialPortalVeilWetness.i1[0]";
connectAttr "MaterialPortalVeilWetness1.o" "MaterialPortalVeilWetness.i1[1]";
connectAttr "MaterialPortalVeilWetness2.o" "MaterialPortalVeilWetness.i1[2]";
connectAttr "MaterialPortalVeilWetness3.o" "MaterialPortalVeilWetness.i1[3]";
connectAttr "MaterialPortalVeilWetness4.o" "MaterialPortalVeilWetness.i1[4]";
connectAttr "MaterialPortalVeilLobularShape.ocr" "MaterialPortalVeilWetness0.i1"
		;
connectAttr "MaterialPortalVeilIslets.ocr" "MaterialPortalVeilWetness1.i1";
connectAttr "MaterialPortalVeilThreads.o1" "MaterialPortalVeilWetness2.i1";
connectAttr "MaterialPortalVeilTree.o" "MaterialPortalVeilWetness3.i1";
connectAttr "MaterialPortalVeilAdherent.ocr" "MaterialPortalVeilWetness4.i1";
connectAttr "MaterialPortalVeilVeil.o1" "MaterialPortalVeilColourInputLimit.ipr"
		;
connectAttr "MaterialPortalVeilAbove.o1" "MaterialPortalVeilReliefInputLimit.ipr"
		;
connectAttr "MaterialPortalVeilWetness.o1" "MaterialPortalVeilFinishInputLimit.ipr"
		;
connectAttr "MaterialPortalVeilColourInputLimit.opr" "MaterialPortalVeilBody.v";
connectAttr "MaterialPortalVeilFinishInputLimit.opr" "MaterialPortalVeilFinish.v"
		;
connectAttr "MaterialPortalVeilReliefInputLimit.opr" "MaterialPortalVeilFieldSection.v"
		;
connectAttr "MaterialPortalVeilBody.oc" "MaterialPortalVeil.base_color";
connectAttr "MaterialPortalVeilFinish.ocr" "MaterialPortalVeil.specular_roughness"
		;
connectAttr "MaterialPortalVeilImpression.o" "MaterialPortalVeil.n";
connectAttr "MaterialPortalVeilBody.oc" "MaterialPortalVeil.subsurface_color";
connectAttr "MaterialPortalVeilBody.oc" "MaterialPortalVeil.transmission_color";
connectAttr "MaterialPortalVeilFieldSection.ocr" "MaterialPortalVeilImpression.bv"
		;
connectAttr "MaterialPortalVeil.out" "MaterialPortalVeilCasting.ss";
connectAttr "MaterialPortalVeilCouponShape.iog" "MaterialPortalVeilCasting.dsm" 
		-na;
connectAttr "MaterialPortalVeilCasting.msg" "materialInfo8.sg";
connectAttr "polyCube8.out" "polyBevel8.ip";
connectAttr "MaterialPortalVeilCouponShape.wm" "polyBevel8.mp";
connectAttr "MaterialPortalVeilFieldSection.ocr" "MaterialPortalVeilRead.i1x";
connectAttr "MaterialPortalVeilFinish.ocr" "MaterialPortalVeilRead.i1y";
connectAttr "MaterialRenalCapsuleBreadthFrame.o" "MaterialRenalCapsuleBreadth.uv"
		;
connectAttr "MaterialRenalCapsuleBreadthFrame.ofs" "MaterialRenalCapsuleBreadth.fs"
		;
connectAttr "MaterialRenalCapsuleLengthFrame.o" "MaterialRenalCapsuleLength.uv";
connectAttr "MaterialRenalCapsuleLengthFrame.ofs" "MaterialRenalCapsuleLength.fs"
		;
connectAttr "MaterialRenalCapsuleLobularShapeMatrix.o" "MaterialRenalCapsuleLobularShape.uv"
		;
connectAttr "MaterialRenalCapsuleLobularShapeMatrix.ofs" "MaterialRenalCapsuleLobularShape.fs"
		;
connectAttr "MaterialRenalCapsuleFlankMatrix.o" "MaterialRenalCapsuleFlank.uv";
connectAttr "MaterialRenalCapsuleFlankMatrix.ofs" "MaterialRenalCapsuleFlank.fs"
		;
connectAttr "MaterialRenalCapsuleIsletsMatrix.o" "MaterialRenalCapsuleIslets.uv"
		;
connectAttr "MaterialRenalCapsuleIsletsMatrix.ofs" "MaterialRenalCapsuleIslets.fs"
		;
connectAttr "MaterialRenalCapsuleSurfaceMatrix.o" "MaterialRenalCapsuleSurface.uv"
		;
connectAttr "MaterialRenalCapsuleSurfaceMatrix.ofs" "MaterialRenalCapsuleSurface.fs"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleSpineCurveLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleSpineCurveLimit.opr" "MaterialRenalCapsuleSpineCurve.v"
		;
connectAttr "MaterialRenalCapsuleMeander0.o" "MaterialRenalCapsuleMeander.i1[0]"
		;
connectAttr "MaterialRenalCapsuleMeander1.o" "MaterialRenalCapsuleMeander.i1[1]"
		;
connectAttr "MaterialRenalCapsuleSpineCurve.ocr" "MaterialRenalCapsuleMeander0.i1"
		;
connectAttr "MaterialRenalCapsuleLobularShape.ocr" "MaterialRenalCapsuleMeander1.i1"
		;
connectAttr "MaterialRenalCapsuleMidline0.o" "MaterialRenalCapsuleMidline.i1[0]"
		;
connectAttr "MaterialRenalCapsuleMidline1.o" "MaterialRenalCapsuleMidline.i1[1]"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleMidline0.i1";
connectAttr "MaterialRenalCapsuleMeander.o1" "MaterialRenalCapsuleMidline1.i1";
connectAttr "MaterialRenalCapsuleFromMain0.o" "MaterialRenalCapsuleFromMain.i1[0]"
		;
connectAttr "MaterialRenalCapsuleFromMain1.o" "MaterialRenalCapsuleFromMain.i1[1]"
		;
connectAttr "MaterialRenalCapsuleLength.ocr" "MaterialRenalCapsuleFromMain0.i1";
connectAttr "MaterialRenalCapsuleMidline.o1" "MaterialRenalCapsuleFromMain1.i1";
connectAttr "MaterialRenalCapsuleFromMain.o1" "MaterialRenalCapsuleCentralLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleCentralLimit.opr" "MaterialRenalCapsuleCentral.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot0At0.o" "MaterialRenalCapsuleOffshoot0At.i1[0]"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleOffshoot0At0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0At.o1" "MaterialRenalCapsuleOffshoot0Fan.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0At.o1" "MaterialRenalCapsuleOffshoot0Fan.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Delta0.o" "MaterialRenalCapsuleOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Delta1.o" "MaterialRenalCapsuleOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot0At.o1" "MaterialRenalCapsuleOffshoot0Delta0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Fan.o" "MaterialRenalCapsuleOffshoot0Delta1.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Tangent0.o" "MaterialRenalCapsuleOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot0At.o1" "MaterialRenalCapsuleOffshoot0Tangent0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Across0.o" "MaterialRenalCapsuleOffshoot0Across.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Across1.o" "MaterialRenalCapsuleOffshoot0Across.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Across2.o" "MaterialRenalCapsuleOffshoot0Across.i1[2]"
		;
connectAttr "MaterialRenalCapsuleFromMain.o1" "MaterialRenalCapsuleOffshoot0Across0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Delta.o1" "MaterialRenalCapsuleOffshoot0Across1.i1"
		;
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleOffshoot0Across2.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Across.o1" "MaterialRenalCapsuleOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot0TipLimit.opr" "MaterialRenalCapsuleOffshoot0Tip.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Tangent.o1" "MaterialRenalCapsuleOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot0EndLimit.opr" "MaterialRenalCapsuleOffshoot0End.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Tip.ocr" "MaterialRenalCapsuleOffshoot0Reach.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot0End.ocr" "MaterialRenalCapsuleOffshoot0Reach.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot1At0.o" "MaterialRenalCapsuleOffshoot1At.i1[0]"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleOffshoot1At0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1At.o1" "MaterialRenalCapsuleOffshoot1Fan.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1At.o1" "MaterialRenalCapsuleOffshoot1Fan.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Delta0.o" "MaterialRenalCapsuleOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Delta1.o" "MaterialRenalCapsuleOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot1At.o1" "MaterialRenalCapsuleOffshoot1Delta0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Fan.o" "MaterialRenalCapsuleOffshoot1Delta1.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Tangent0.o" "MaterialRenalCapsuleOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot1At.o1" "MaterialRenalCapsuleOffshoot1Tangent0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Across0.o" "MaterialRenalCapsuleOffshoot1Across.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Across1.o" "MaterialRenalCapsuleOffshoot1Across.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Across2.o" "MaterialRenalCapsuleOffshoot1Across.i1[2]"
		;
connectAttr "MaterialRenalCapsuleFromMain.o1" "MaterialRenalCapsuleOffshoot1Across0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Delta.o1" "MaterialRenalCapsuleOffshoot1Across1.i1"
		;
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleOffshoot1Across2.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Across.o1" "MaterialRenalCapsuleOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot1TipLimit.opr" "MaterialRenalCapsuleOffshoot1Tip.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Tangent.o1" "MaterialRenalCapsuleOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot1EndLimit.opr" "MaterialRenalCapsuleOffshoot1End.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Tip.ocr" "MaterialRenalCapsuleOffshoot1Reach.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot1End.ocr" "MaterialRenalCapsuleOffshoot1Reach.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot2At0.o" "MaterialRenalCapsuleOffshoot2At.i1[0]"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleOffshoot2At0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2At.o1" "MaterialRenalCapsuleOffshoot2Fan.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2At.o1" "MaterialRenalCapsuleOffshoot2Fan.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Delta0.o" "MaterialRenalCapsuleOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Delta1.o" "MaterialRenalCapsuleOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot2At.o1" "MaterialRenalCapsuleOffshoot2Delta0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Fan.o" "MaterialRenalCapsuleOffshoot2Delta1.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Tangent0.o" "MaterialRenalCapsuleOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot2At.o1" "MaterialRenalCapsuleOffshoot2Tangent0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Across0.o" "MaterialRenalCapsuleOffshoot2Across.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Across1.o" "MaterialRenalCapsuleOffshoot2Across.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Across2.o" "MaterialRenalCapsuleOffshoot2Across.i1[2]"
		;
connectAttr "MaterialRenalCapsuleFromMain.o1" "MaterialRenalCapsuleOffshoot2Across0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Delta.o1" "MaterialRenalCapsuleOffshoot2Across1.i1"
		;
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleOffshoot2Across2.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Across.o1" "MaterialRenalCapsuleOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot2TipLimit.opr" "MaterialRenalCapsuleOffshoot2Tip.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Tangent.o1" "MaterialRenalCapsuleOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot2EndLimit.opr" "MaterialRenalCapsuleOffshoot2End.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Tip.ocr" "MaterialRenalCapsuleOffshoot2Reach.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot2End.ocr" "MaterialRenalCapsuleOffshoot2Reach.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot3At0.o" "MaterialRenalCapsuleOffshoot3At.i1[0]"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleOffshoot3At0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3At.o1" "MaterialRenalCapsuleOffshoot3Fan.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3At.o1" "MaterialRenalCapsuleOffshoot3Fan.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Delta0.o" "MaterialRenalCapsuleOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Delta1.o" "MaterialRenalCapsuleOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot3At.o1" "MaterialRenalCapsuleOffshoot3Delta0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Fan.o" "MaterialRenalCapsuleOffshoot3Delta1.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Tangent0.o" "MaterialRenalCapsuleOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot3At.o1" "MaterialRenalCapsuleOffshoot3Tangent0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Across0.o" "MaterialRenalCapsuleOffshoot3Across.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Across1.o" "MaterialRenalCapsuleOffshoot3Across.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Across2.o" "MaterialRenalCapsuleOffshoot3Across.i1[2]"
		;
connectAttr "MaterialRenalCapsuleFromMain.o1" "MaterialRenalCapsuleOffshoot3Across0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Delta.o1" "MaterialRenalCapsuleOffshoot3Across1.i1"
		;
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleOffshoot3Across2.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Across.o1" "MaterialRenalCapsuleOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot3TipLimit.opr" "MaterialRenalCapsuleOffshoot3Tip.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Tangent.o1" "MaterialRenalCapsuleOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot3EndLimit.opr" "MaterialRenalCapsuleOffshoot3End.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Tip.ocr" "MaterialRenalCapsuleOffshoot3Reach.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot3End.ocr" "MaterialRenalCapsuleOffshoot3Reach.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot4At0.o" "MaterialRenalCapsuleOffshoot4At.i1[0]"
		;
connectAttr "MaterialRenalCapsuleBreadth.ocr" "MaterialRenalCapsuleOffshoot4At0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4At.o1" "MaterialRenalCapsuleOffshoot4Fan.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4At.o1" "MaterialRenalCapsuleOffshoot4Fan.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Delta0.o" "MaterialRenalCapsuleOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Delta1.o" "MaterialRenalCapsuleOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot4At.o1" "MaterialRenalCapsuleOffshoot4Delta0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Fan.o" "MaterialRenalCapsuleOffshoot4Delta1.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Tangent0.o" "MaterialRenalCapsuleOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot4At.o1" "MaterialRenalCapsuleOffshoot4Tangent0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Across0.o" "MaterialRenalCapsuleOffshoot4Across.i1[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Across1.o" "MaterialRenalCapsuleOffshoot4Across.i1[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Across2.o" "MaterialRenalCapsuleOffshoot4Across.i1[2]"
		;
connectAttr "MaterialRenalCapsuleFromMain.o1" "MaterialRenalCapsuleOffshoot4Across0.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Delta.o1" "MaterialRenalCapsuleOffshoot4Across1.i1"
		;
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleOffshoot4Across2.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Across.o1" "MaterialRenalCapsuleOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot4TipLimit.opr" "MaterialRenalCapsuleOffshoot4Tip.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Tangent.o1" "MaterialRenalCapsuleOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleOffshoot4EndLimit.opr" "MaterialRenalCapsuleOffshoot4End.v"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Tip.ocr" "MaterialRenalCapsuleOffshoot4Reach.i1"
		;
connectAttr "MaterialRenalCapsuleOffshoot4End.ocr" "MaterialRenalCapsuleOffshoot4Reach.i2"
		;
connectAttr "MaterialRenalCapsuleOffshoot0Reach.o" "MaterialRenalCapsuleFork.i[0]"
		;
connectAttr "MaterialRenalCapsuleOffshoot1Reach.o" "MaterialRenalCapsuleFork.i[1]"
		;
connectAttr "MaterialRenalCapsuleOffshoot2Reach.o" "MaterialRenalCapsuleFork.i[2]"
		;
connectAttr "MaterialRenalCapsuleOffshoot3Reach.o" "MaterialRenalCapsuleFork.i[3]"
		;
connectAttr "MaterialRenalCapsuleOffshoot4Reach.o" "MaterialRenalCapsuleFork.i[4]"
		;
connectAttr "MaterialRenalCapsuleCentral.ocr" "MaterialRenalCapsuleTree.i[0]";
connectAttr "MaterialRenalCapsuleFork.o" "MaterialRenalCapsuleTree.i[1]";
connectAttr "MaterialRenalCapsuleMembraneMatrix.o" "MaterialRenalCapsuleMembrane.uv"
		;
connectAttr "MaterialRenalCapsuleMembraneMatrix.ofs" "MaterialRenalCapsuleMembrane.fs"
		;
connectAttr "MaterialRenalCapsuleThreads0.o" "MaterialRenalCapsuleThreads.i1[0]"
		;
connectAttr "MaterialRenalCapsuleThreads1.o" "MaterialRenalCapsuleThreads.i1[1]"
		;
connectAttr "MaterialRenalCapsuleMembrane.ocr" "MaterialRenalCapsuleThreads0.i1"
		;
connectAttr "MaterialRenalCapsuleSurface.ocr" "MaterialRenalCapsuleThreads1.i1";
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleAdherentLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleAdherentLimit.opr" "MaterialRenalCapsuleAdherent.v"
		;
connectAttr "MaterialRenalCapsuleAdherent.ocr" "MaterialRenalCapsuleIslands.i1";
connectAttr "MaterialRenalCapsuleLobularShape.ocr" "MaterialRenalCapsuleIslands.i2"
		;
connectAttr "MaterialRenalCapsuleVeil0.o" "MaterialRenalCapsuleVeil.i1[0]";
connectAttr "MaterialRenalCapsuleVeil1.o" "MaterialRenalCapsuleVeil.i1[1]";
connectAttr "MaterialRenalCapsuleVeil2.o" "MaterialRenalCapsuleVeil.i1[2]";
connectAttr "MaterialRenalCapsuleVeil3.o" "MaterialRenalCapsuleVeil.i1[3]";
connectAttr "MaterialRenalCapsuleVeil4.o" "MaterialRenalCapsuleVeil.i1[4]";
connectAttr "MaterialRenalCapsuleLobularShape.ocr" "MaterialRenalCapsuleVeil0.i1"
		;
connectAttr "MaterialRenalCapsuleTree.o" "MaterialRenalCapsuleVeil1.i1";
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleVeil2.i1";
connectAttr "MaterialRenalCapsuleThreads.o1" "MaterialRenalCapsuleVeil3.i1";
connectAttr "MaterialRenalCapsuleIslands.o" "MaterialRenalCapsuleVeil4.i1";
connectAttr "MaterialRenalCapsuleAbove0.o" "MaterialRenalCapsuleAbove.i1[0]";
connectAttr "MaterialRenalCapsuleAbove1.o" "MaterialRenalCapsuleAbove.i1[1]";
connectAttr "MaterialRenalCapsuleAbove2.o" "MaterialRenalCapsuleAbove.i1[2]";
connectAttr "MaterialRenalCapsuleAbove3.o" "MaterialRenalCapsuleAbove.i1[3]";
connectAttr "MaterialRenalCapsuleAbove4.o" "MaterialRenalCapsuleAbove.i1[4]";
connectAttr "MaterialRenalCapsuleAbove5.o" "MaterialRenalCapsuleAbove.i1[5]";
connectAttr "MaterialRenalCapsuleLobularShape.ocr" "MaterialRenalCapsuleAbove0.i1"
		;
connectAttr "MaterialRenalCapsuleThreads.o1" "MaterialRenalCapsuleAbove1.i1";
connectAttr "MaterialRenalCapsuleCentral.ocr" "MaterialRenalCapsuleAbove2.i1";
connectAttr "MaterialRenalCapsuleFork.o" "MaterialRenalCapsuleAbove3.i1";
connectAttr "MaterialRenalCapsuleIslands.o" "MaterialRenalCapsuleAbove4.i1";
connectAttr "MaterialRenalCapsuleFlank.ocr" "MaterialRenalCapsuleAbove5.i1";
connectAttr "MaterialRenalCapsuleWetness0.o" "MaterialRenalCapsuleWetness.i1[0]"
		;
connectAttr "MaterialRenalCapsuleWetness1.o" "MaterialRenalCapsuleWetness.i1[1]"
		;
connectAttr "MaterialRenalCapsuleWetness2.o" "MaterialRenalCapsuleWetness.i1[2]"
		;
connectAttr "MaterialRenalCapsuleWetness3.o" "MaterialRenalCapsuleWetness.i1[3]"
		;
connectAttr "MaterialRenalCapsuleWetness4.o" "MaterialRenalCapsuleWetness.i1[4]"
		;
connectAttr "MaterialRenalCapsuleLobularShape.ocr" "MaterialRenalCapsuleWetness0.i1"
		;
connectAttr "MaterialRenalCapsuleIslets.ocr" "MaterialRenalCapsuleWetness1.i1";
connectAttr "MaterialRenalCapsuleThreads.o1" "MaterialRenalCapsuleWetness2.i1";
connectAttr "MaterialRenalCapsuleTree.o" "MaterialRenalCapsuleWetness3.i1";
connectAttr "MaterialRenalCapsuleAdherent.ocr" "MaterialRenalCapsuleWetness4.i1"
		;
connectAttr "MaterialRenalCapsuleVeil.o1" "MaterialRenalCapsuleColourInputLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleAbove.o1" "MaterialRenalCapsuleReliefInputLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleWetness.o1" "MaterialRenalCapsuleFinishInputLimit.ipr"
		;
connectAttr "MaterialRenalCapsuleColourInputLimit.opr" "MaterialRenalCapsuleBody.v"
		;
connectAttr "MaterialRenalCapsuleFinishInputLimit.opr" "MaterialRenalCapsuleFinish.v"
		;
connectAttr "MaterialRenalCapsuleReliefInputLimit.opr" "MaterialRenalCapsuleFieldSection.v"
		;
connectAttr "MaterialRenalCapsuleBody.oc" "MaterialRenalCapsule.base_color";
connectAttr "MaterialRenalCapsuleFinish.ocr" "MaterialRenalCapsule.specular_roughness"
		;
connectAttr "MaterialRenalCapsuleImpression.o" "MaterialRenalCapsule.n";
connectAttr "MaterialRenalCapsuleBody.oc" "MaterialRenalCapsule.subsurface_color"
		;
connectAttr "MaterialRenalCapsuleBody.oc" "MaterialRenalCapsule.transmission_color"
		;
connectAttr "MaterialRenalCapsuleFieldSection.ocr" "MaterialRenalCapsuleImpression.bv"
		;
connectAttr "MaterialRenalCapsule.out" "MaterialRenalCapsuleCasting.ss";
connectAttr "MaterialRenalCapsuleCouponShape.iog" "MaterialRenalCapsuleCasting.dsm"
		 -na;
connectAttr "MaterialRenalCapsuleCasting.msg" "materialInfo9.sg";
connectAttr "polyCube9.out" "polyBevel9.ip";
connectAttr "MaterialRenalCapsuleCouponShape.wm" "polyBevel9.mp";
connectAttr "MaterialRenalCapsuleFieldSection.ocr" "MaterialRenalCapsuleRead.i1x"
		;
connectAttr "MaterialRenalCapsuleFinish.ocr" "MaterialRenalCapsuleRead.i1y";
connectAttr "MaterialCorticalPiaBreadthFrame.o" "MaterialCorticalPiaBreadth.uv";
connectAttr "MaterialCorticalPiaBreadthFrame.ofs" "MaterialCorticalPiaBreadth.fs"
		;
connectAttr "MaterialCorticalPiaLengthFrame.o" "MaterialCorticalPiaLength.uv";
connectAttr "MaterialCorticalPiaLengthFrame.ofs" "MaterialCorticalPiaLength.fs";
connectAttr "MaterialCorticalPiaLobularShapeMatrix.o" "MaterialCorticalPiaLobularShape.uv"
		;
connectAttr "MaterialCorticalPiaLobularShapeMatrix.ofs" "MaterialCorticalPiaLobularShape.fs"
		;
connectAttr "MaterialCorticalPiaFlankMatrix.o" "MaterialCorticalPiaFlank.uv";
connectAttr "MaterialCorticalPiaFlankMatrix.ofs" "MaterialCorticalPiaFlank.fs";
connectAttr "MaterialCorticalPiaIsletsMatrix.o" "MaterialCorticalPiaIslets.uv";
connectAttr "MaterialCorticalPiaIsletsMatrix.ofs" "MaterialCorticalPiaIslets.fs"
		;
connectAttr "MaterialCorticalPiaSurfaceMatrix.o" "MaterialCorticalPiaSurface.uv"
		;
connectAttr "MaterialCorticalPiaSurfaceMatrix.ofs" "MaterialCorticalPiaSurface.fs"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaSpineCurveLimit.ipr"
		;
connectAttr "MaterialCorticalPiaSpineCurveLimit.opr" "MaterialCorticalPiaSpineCurve.v"
		;
connectAttr "MaterialCorticalPiaMeander0.o" "MaterialCorticalPiaMeander.i1[0]";
connectAttr "MaterialCorticalPiaMeander1.o" "MaterialCorticalPiaMeander.i1[1]";
connectAttr "MaterialCorticalPiaSpineCurve.ocr" "MaterialCorticalPiaMeander0.i1"
		;
connectAttr "MaterialCorticalPiaLobularShape.ocr" "MaterialCorticalPiaMeander1.i1"
		;
connectAttr "MaterialCorticalPiaMidline0.o" "MaterialCorticalPiaMidline.i1[0]";
connectAttr "MaterialCorticalPiaMidline1.o" "MaterialCorticalPiaMidline.i1[1]";
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaMidline0.i1";
connectAttr "MaterialCorticalPiaMeander.o1" "MaterialCorticalPiaMidline1.i1";
connectAttr "MaterialCorticalPiaFromMain0.o" "MaterialCorticalPiaFromMain.i1[0]"
		;
connectAttr "MaterialCorticalPiaFromMain1.o" "MaterialCorticalPiaFromMain.i1[1]"
		;
connectAttr "MaterialCorticalPiaLength.ocr" "MaterialCorticalPiaFromMain0.i1";
connectAttr "MaterialCorticalPiaMidline.o1" "MaterialCorticalPiaFromMain1.i1";
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaCentralLimit.ipr"
		;
connectAttr "MaterialCorticalPiaCentralLimit.opr" "MaterialCorticalPiaCentral.v"
		;
connectAttr "MaterialCorticalPiaOffshoot0At0.o" "MaterialCorticalPiaOffshoot0At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot0At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0At.o1" "MaterialCorticalPiaOffshoot0Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0At.o1" "MaterialCorticalPiaOffshoot0Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot0Delta0.o" "MaterialCorticalPiaOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot0Delta1.o" "MaterialCorticalPiaOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot0At.o1" "MaterialCorticalPiaOffshoot0Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0Fan.o" "MaterialCorticalPiaOffshoot0Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0Tangent0.o" "MaterialCorticalPiaOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot0At.o1" "MaterialCorticalPiaOffshoot0Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0Across0.o" "MaterialCorticalPiaOffshoot0Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot0Across1.o" "MaterialCorticalPiaOffshoot0Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot0Across2.o" "MaterialCorticalPiaOffshoot0Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot0Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0Delta.o1" "MaterialCorticalPiaOffshoot0Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot0Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0Across.o1" "MaterialCorticalPiaOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot0TipLimit.opr" "MaterialCorticalPiaOffshoot0Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot0Tangent.o1" "MaterialCorticalPiaOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot0EndLimit.opr" "MaterialCorticalPiaOffshoot0End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot0Tip.ocr" "MaterialCorticalPiaOffshoot0Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot0End.ocr" "MaterialCorticalPiaOffshoot0Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot1At0.o" "MaterialCorticalPiaOffshoot1At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot1At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1At.o1" "MaterialCorticalPiaOffshoot1Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1At.o1" "MaterialCorticalPiaOffshoot1Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot1Delta0.o" "MaterialCorticalPiaOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot1Delta1.o" "MaterialCorticalPiaOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot1At.o1" "MaterialCorticalPiaOffshoot1Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1Fan.o" "MaterialCorticalPiaOffshoot1Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1Tangent0.o" "MaterialCorticalPiaOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot1At.o1" "MaterialCorticalPiaOffshoot1Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1Across0.o" "MaterialCorticalPiaOffshoot1Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot1Across1.o" "MaterialCorticalPiaOffshoot1Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot1Across2.o" "MaterialCorticalPiaOffshoot1Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot1Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1Delta.o1" "MaterialCorticalPiaOffshoot1Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot1Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1Across.o1" "MaterialCorticalPiaOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot1TipLimit.opr" "MaterialCorticalPiaOffshoot1Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot1Tangent.o1" "MaterialCorticalPiaOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot1EndLimit.opr" "MaterialCorticalPiaOffshoot1End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot1Tip.ocr" "MaterialCorticalPiaOffshoot1Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot1End.ocr" "MaterialCorticalPiaOffshoot1Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot2At0.o" "MaterialCorticalPiaOffshoot2At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot2At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2At.o1" "MaterialCorticalPiaOffshoot2Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2At.o1" "MaterialCorticalPiaOffshoot2Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot2Delta0.o" "MaterialCorticalPiaOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot2Delta1.o" "MaterialCorticalPiaOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot2At.o1" "MaterialCorticalPiaOffshoot2Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2Fan.o" "MaterialCorticalPiaOffshoot2Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2Tangent0.o" "MaterialCorticalPiaOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot2At.o1" "MaterialCorticalPiaOffshoot2Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2Across0.o" "MaterialCorticalPiaOffshoot2Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot2Across1.o" "MaterialCorticalPiaOffshoot2Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot2Across2.o" "MaterialCorticalPiaOffshoot2Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot2Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2Delta.o1" "MaterialCorticalPiaOffshoot2Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot2Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2Across.o1" "MaterialCorticalPiaOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot2TipLimit.opr" "MaterialCorticalPiaOffshoot2Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot2Tangent.o1" "MaterialCorticalPiaOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot2EndLimit.opr" "MaterialCorticalPiaOffshoot2End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot2Tip.ocr" "MaterialCorticalPiaOffshoot2Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot2End.ocr" "MaterialCorticalPiaOffshoot2Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot3At0.o" "MaterialCorticalPiaOffshoot3At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot3At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3At.o1" "MaterialCorticalPiaOffshoot3Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3At.o1" "MaterialCorticalPiaOffshoot3Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot3Delta0.o" "MaterialCorticalPiaOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot3Delta1.o" "MaterialCorticalPiaOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot3At.o1" "MaterialCorticalPiaOffshoot3Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3Fan.o" "MaterialCorticalPiaOffshoot3Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3Tangent0.o" "MaterialCorticalPiaOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot3At.o1" "MaterialCorticalPiaOffshoot3Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3Across0.o" "MaterialCorticalPiaOffshoot3Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot3Across1.o" "MaterialCorticalPiaOffshoot3Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot3Across2.o" "MaterialCorticalPiaOffshoot3Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot3Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3Delta.o1" "MaterialCorticalPiaOffshoot3Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot3Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3Across.o1" "MaterialCorticalPiaOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot3TipLimit.opr" "MaterialCorticalPiaOffshoot3Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot3Tangent.o1" "MaterialCorticalPiaOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot3EndLimit.opr" "MaterialCorticalPiaOffshoot3End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot3Tip.ocr" "MaterialCorticalPiaOffshoot3Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot3End.ocr" "MaterialCorticalPiaOffshoot3Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot4At0.o" "MaterialCorticalPiaOffshoot4At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot4At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4At.o1" "MaterialCorticalPiaOffshoot4Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4At.o1" "MaterialCorticalPiaOffshoot4Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot4Delta0.o" "MaterialCorticalPiaOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot4Delta1.o" "MaterialCorticalPiaOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot4At.o1" "MaterialCorticalPiaOffshoot4Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4Fan.o" "MaterialCorticalPiaOffshoot4Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4Tangent0.o" "MaterialCorticalPiaOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot4At.o1" "MaterialCorticalPiaOffshoot4Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4Across0.o" "MaterialCorticalPiaOffshoot4Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot4Across1.o" "MaterialCorticalPiaOffshoot4Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot4Across2.o" "MaterialCorticalPiaOffshoot4Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot4Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4Delta.o1" "MaterialCorticalPiaOffshoot4Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot4Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4Across.o1" "MaterialCorticalPiaOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot4TipLimit.opr" "MaterialCorticalPiaOffshoot4Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot4Tangent.o1" "MaterialCorticalPiaOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot4EndLimit.opr" "MaterialCorticalPiaOffshoot4End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot4Tip.ocr" "MaterialCorticalPiaOffshoot4Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot4End.ocr" "MaterialCorticalPiaOffshoot4Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot5At0.o" "MaterialCorticalPiaOffshoot5At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot5At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5At.o1" "MaterialCorticalPiaOffshoot5Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5At.o1" "MaterialCorticalPiaOffshoot5Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot5Delta0.o" "MaterialCorticalPiaOffshoot5Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot5Delta1.o" "MaterialCorticalPiaOffshoot5Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot5At.o1" "MaterialCorticalPiaOffshoot5Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5Fan.o" "MaterialCorticalPiaOffshoot5Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5Tangent0.o" "MaterialCorticalPiaOffshoot5Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot5At.o1" "MaterialCorticalPiaOffshoot5Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5Across0.o" "MaterialCorticalPiaOffshoot5Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot5Across1.o" "MaterialCorticalPiaOffshoot5Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot5Across2.o" "MaterialCorticalPiaOffshoot5Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot5Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5Delta.o1" "MaterialCorticalPiaOffshoot5Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot5Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5Across.o1" "MaterialCorticalPiaOffshoot5TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot5TipLimit.opr" "MaterialCorticalPiaOffshoot5Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot5Tangent.o1" "MaterialCorticalPiaOffshoot5EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot5EndLimit.opr" "MaterialCorticalPiaOffshoot5End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot5Tip.ocr" "MaterialCorticalPiaOffshoot5Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot5End.ocr" "MaterialCorticalPiaOffshoot5Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot6At0.o" "MaterialCorticalPiaOffshoot6At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot6At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6At.o1" "MaterialCorticalPiaOffshoot6Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6At.o1" "MaterialCorticalPiaOffshoot6Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot6Delta0.o" "MaterialCorticalPiaOffshoot6Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot6Delta1.o" "MaterialCorticalPiaOffshoot6Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot6At.o1" "MaterialCorticalPiaOffshoot6Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6Fan.o" "MaterialCorticalPiaOffshoot6Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6Tangent0.o" "MaterialCorticalPiaOffshoot6Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot6At.o1" "MaterialCorticalPiaOffshoot6Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6Across0.o" "MaterialCorticalPiaOffshoot6Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot6Across1.o" "MaterialCorticalPiaOffshoot6Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot6Across2.o" "MaterialCorticalPiaOffshoot6Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot6Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6Delta.o1" "MaterialCorticalPiaOffshoot6Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot6Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6Across.o1" "MaterialCorticalPiaOffshoot6TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot6TipLimit.opr" "MaterialCorticalPiaOffshoot6Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot6Tangent.o1" "MaterialCorticalPiaOffshoot6EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot6EndLimit.opr" "MaterialCorticalPiaOffshoot6End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot6Tip.ocr" "MaterialCorticalPiaOffshoot6Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot6End.ocr" "MaterialCorticalPiaOffshoot6Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot7At0.o" "MaterialCorticalPiaOffshoot7At.i1[0]"
		;
connectAttr "MaterialCorticalPiaBreadth.ocr" "MaterialCorticalPiaOffshoot7At0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7At.o1" "MaterialCorticalPiaOffshoot7Fan.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7At.o1" "MaterialCorticalPiaOffshoot7Fan.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot7Delta0.o" "MaterialCorticalPiaOffshoot7Delta.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot7Delta1.o" "MaterialCorticalPiaOffshoot7Delta.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot7At.o1" "MaterialCorticalPiaOffshoot7Delta0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7Fan.o" "MaterialCorticalPiaOffshoot7Delta1.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7Tangent0.o" "MaterialCorticalPiaOffshoot7Tangent.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot7At.o1" "MaterialCorticalPiaOffshoot7Tangent0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7Across0.o" "MaterialCorticalPiaOffshoot7Across.i1[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot7Across1.o" "MaterialCorticalPiaOffshoot7Across.i1[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot7Across2.o" "MaterialCorticalPiaOffshoot7Across.i1[2]"
		;
connectAttr "MaterialCorticalPiaFromMain.o1" "MaterialCorticalPiaOffshoot7Across0.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7Delta.o1" "MaterialCorticalPiaOffshoot7Across1.i1"
		;
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaOffshoot7Across2.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7Across.o1" "MaterialCorticalPiaOffshoot7TipLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot7TipLimit.opr" "MaterialCorticalPiaOffshoot7Tip.v"
		;
connectAttr "MaterialCorticalPiaOffshoot7Tangent.o1" "MaterialCorticalPiaOffshoot7EndLimit.ipr"
		;
connectAttr "MaterialCorticalPiaOffshoot7EndLimit.opr" "MaterialCorticalPiaOffshoot7End.v"
		;
connectAttr "MaterialCorticalPiaOffshoot7Tip.ocr" "MaterialCorticalPiaOffshoot7Reach.i1"
		;
connectAttr "MaterialCorticalPiaOffshoot7End.ocr" "MaterialCorticalPiaOffshoot7Reach.i2"
		;
connectAttr "MaterialCorticalPiaOffshoot0Reach.o" "MaterialCorticalPiaFork.i[0]"
		;
connectAttr "MaterialCorticalPiaOffshoot1Reach.o" "MaterialCorticalPiaFork.i[1]"
		;
connectAttr "MaterialCorticalPiaOffshoot2Reach.o" "MaterialCorticalPiaFork.i[2]"
		;
connectAttr "MaterialCorticalPiaOffshoot3Reach.o" "MaterialCorticalPiaFork.i[3]"
		;
connectAttr "MaterialCorticalPiaOffshoot4Reach.o" "MaterialCorticalPiaFork.i[4]"
		;
connectAttr "MaterialCorticalPiaOffshoot5Reach.o" "MaterialCorticalPiaFork.i[5]"
		;
connectAttr "MaterialCorticalPiaOffshoot6Reach.o" "MaterialCorticalPiaFork.i[6]"
		;
connectAttr "MaterialCorticalPiaOffshoot7Reach.o" "MaterialCorticalPiaFork.i[7]"
		;
connectAttr "MaterialCorticalPiaCentral.ocr" "MaterialCorticalPiaTree.i[0]";
connectAttr "MaterialCorticalPiaFork.o" "MaterialCorticalPiaTree.i[1]";
connectAttr "MaterialCorticalPiaMembraneMatrix.o" "MaterialCorticalPiaMembrane.uv"
		;
connectAttr "MaterialCorticalPiaMembraneMatrix.ofs" "MaterialCorticalPiaMembrane.fs"
		;
connectAttr "MaterialCorticalPiaThreads0.o" "MaterialCorticalPiaThreads.i1[0]";
connectAttr "MaterialCorticalPiaThreads1.o" "MaterialCorticalPiaThreads.i1[1]";
connectAttr "MaterialCorticalPiaMembrane.ocr" "MaterialCorticalPiaThreads0.i1";
connectAttr "MaterialCorticalPiaSurface.ocr" "MaterialCorticalPiaThreads1.i1";
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaAdherentLimit.ipr"
		;
connectAttr "MaterialCorticalPiaAdherentLimit.opr" "MaterialCorticalPiaAdherent.v"
		;
connectAttr "MaterialCorticalPiaAdherent.ocr" "MaterialCorticalPiaIslands.i1";
connectAttr "MaterialCorticalPiaLobularShape.ocr" "MaterialCorticalPiaIslands.i2"
		;
connectAttr "MaterialCorticalPiaVeil0.o" "MaterialCorticalPiaVeil.i1[0]";
connectAttr "MaterialCorticalPiaVeil1.o" "MaterialCorticalPiaVeil.i1[1]";
connectAttr "MaterialCorticalPiaVeil2.o" "MaterialCorticalPiaVeil.i1[2]";
connectAttr "MaterialCorticalPiaVeil3.o" "MaterialCorticalPiaVeil.i1[3]";
connectAttr "MaterialCorticalPiaVeil4.o" "MaterialCorticalPiaVeil.i1[4]";
connectAttr "MaterialCorticalPiaLobularShape.ocr" "MaterialCorticalPiaVeil0.i1";
connectAttr "MaterialCorticalPiaTree.o" "MaterialCorticalPiaVeil1.i1";
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaVeil2.i1";
connectAttr "MaterialCorticalPiaThreads.o1" "MaterialCorticalPiaVeil3.i1";
connectAttr "MaterialCorticalPiaIslands.o" "MaterialCorticalPiaVeil4.i1";
connectAttr "MaterialCorticalPiaAbove0.o" "MaterialCorticalPiaAbove.i1[0]";
connectAttr "MaterialCorticalPiaAbove1.o" "MaterialCorticalPiaAbove.i1[1]";
connectAttr "MaterialCorticalPiaAbove2.o" "MaterialCorticalPiaAbove.i1[2]";
connectAttr "MaterialCorticalPiaAbove3.o" "MaterialCorticalPiaAbove.i1[3]";
connectAttr "MaterialCorticalPiaAbove4.o" "MaterialCorticalPiaAbove.i1[4]";
connectAttr "MaterialCorticalPiaAbove5.o" "MaterialCorticalPiaAbove.i1[5]";
connectAttr "MaterialCorticalPiaLobularShape.ocr" "MaterialCorticalPiaAbove0.i1"
		;
connectAttr "MaterialCorticalPiaThreads.o1" "MaterialCorticalPiaAbove1.i1";
connectAttr "MaterialCorticalPiaCentral.ocr" "MaterialCorticalPiaAbove2.i1";
connectAttr "MaterialCorticalPiaFork.o" "MaterialCorticalPiaAbove3.i1";
connectAttr "MaterialCorticalPiaIslands.o" "MaterialCorticalPiaAbove4.i1";
connectAttr "MaterialCorticalPiaFlank.ocr" "MaterialCorticalPiaAbove5.i1";
connectAttr "MaterialCorticalPiaWetness0.o" "MaterialCorticalPiaWetness.i1[0]";
connectAttr "MaterialCorticalPiaWetness1.o" "MaterialCorticalPiaWetness.i1[1]";
connectAttr "MaterialCorticalPiaWetness2.o" "MaterialCorticalPiaWetness.i1[2]";
connectAttr "MaterialCorticalPiaWetness3.o" "MaterialCorticalPiaWetness.i1[3]";
connectAttr "MaterialCorticalPiaWetness4.o" "MaterialCorticalPiaWetness.i1[4]";
connectAttr "MaterialCorticalPiaLobularShape.ocr" "MaterialCorticalPiaWetness0.i1"
		;
connectAttr "MaterialCorticalPiaIslets.ocr" "MaterialCorticalPiaWetness1.i1";
connectAttr "MaterialCorticalPiaThreads.o1" "MaterialCorticalPiaWetness2.i1";
connectAttr "MaterialCorticalPiaTree.o" "MaterialCorticalPiaWetness3.i1";
connectAttr "MaterialCorticalPiaAdherent.ocr" "MaterialCorticalPiaWetness4.i1";
connectAttr "MaterialCorticalPiaVeil.o1" "MaterialCorticalPiaColourInputLimit.ipr"
		;
connectAttr "MaterialCorticalPiaAbove.o1" "MaterialCorticalPiaReliefInputLimit.ipr"
		;
connectAttr "MaterialCorticalPiaWetness.o1" "MaterialCorticalPiaFinishInputLimit.ipr"
		;
connectAttr "MaterialCorticalPiaColourInputLimit.opr" "MaterialCorticalPiaBody.v"
		;
connectAttr "MaterialCorticalPiaFinishInputLimit.opr" "MaterialCorticalPiaFinish.v"
		;
connectAttr "MaterialCorticalPiaReliefInputLimit.opr" "MaterialCorticalPiaFieldSection.v"
		;
connectAttr "MaterialCorticalPiaBody.oc" "MaterialCorticalPia.base_color";
connectAttr "MaterialCorticalPiaFinish.ocr" "MaterialCorticalPia.specular_roughness"
		;
connectAttr "MaterialCorticalPiaImpression.o" "MaterialCorticalPia.n";
connectAttr "MaterialCorticalPiaBody.oc" "MaterialCorticalPia.subsurface_color";
connectAttr "MaterialCorticalPiaBody.oc" "MaterialCorticalPia.transmission_color"
		;
connectAttr "MaterialCorticalPiaFieldSection.ocr" "MaterialCorticalPiaImpression.bv"
		;
connectAttr "MaterialCorticalPia.out" "MaterialCorticalPiaCasting.ss";
connectAttr "MaterialCorticalPiaCouponShape.iog" "MaterialCorticalPiaCasting.dsm"
		 -na;
connectAttr "MaterialCorticalPiaCasting.msg" "materialInfo10.sg";
connectAttr "polyCube10.out" "polyBevel10.ip";
connectAttr "MaterialCorticalPiaCouponShape.wm" "polyBevel10.mp";
connectAttr "MaterialCorticalPiaFieldSection.ocr" "MaterialCorticalPiaRead.i1x";
connectAttr "MaterialCorticalPiaFinish.ocr" "MaterialCorticalPiaRead.i1y";
connectAttr "MaterialCranialDuraBreadthFrame.o" "MaterialCranialDuraBreadth.uv";
connectAttr "MaterialCranialDuraBreadthFrame.ofs" "MaterialCranialDuraBreadth.fs"
		;
connectAttr "MaterialCranialDuraLengthFrame.o" "MaterialCranialDuraLength.uv";
connectAttr "MaterialCranialDuraLengthFrame.ofs" "MaterialCranialDuraLength.fs";
connectAttr "MaterialCranialDuraLobularShapeMatrix.o" "MaterialCranialDuraLobularShape.uv"
		;
connectAttr "MaterialCranialDuraLobularShapeMatrix.ofs" "MaterialCranialDuraLobularShape.fs"
		;
connectAttr "MaterialCranialDuraFlankMatrix.o" "MaterialCranialDuraFlank.uv";
connectAttr "MaterialCranialDuraFlankMatrix.ofs" "MaterialCranialDuraFlank.fs";
connectAttr "MaterialCranialDuraIsletsMatrix.o" "MaterialCranialDuraIslets.uv";
connectAttr "MaterialCranialDuraIsletsMatrix.ofs" "MaterialCranialDuraIslets.fs"
		;
connectAttr "MaterialCranialDuraSurfaceMatrix.o" "MaterialCranialDuraSurface.uv"
		;
connectAttr "MaterialCranialDuraSurfaceMatrix.ofs" "MaterialCranialDuraSurface.fs"
		;
connectAttr "MaterialCranialDuraLength.ocr" "MaterialCranialDuraSpineCurveLimit.ipr"
		;
connectAttr "MaterialCranialDuraSpineCurveLimit.opr" "MaterialCranialDuraSpineCurve.v"
		;
connectAttr "MaterialCranialDuraMeander0.o" "MaterialCranialDuraMeander.i1[0]";
connectAttr "MaterialCranialDuraMeander1.o" "MaterialCranialDuraMeander.i1[1]";
connectAttr "MaterialCranialDuraSpineCurve.ocr" "MaterialCranialDuraMeander0.i1"
		;
connectAttr "MaterialCranialDuraLobularShape.ocr" "MaterialCranialDuraMeander1.i1"
		;
connectAttr "MaterialCranialDuraMidline0.o" "MaterialCranialDuraMidline.i1[0]";
connectAttr "MaterialCranialDuraMidline1.o" "MaterialCranialDuraMidline.i1[1]";
connectAttr "MaterialCranialDuraLength.ocr" "MaterialCranialDuraMidline0.i1";
connectAttr "MaterialCranialDuraMeander.o1" "MaterialCranialDuraMidline1.i1";
connectAttr "MaterialCranialDuraFromMain0.o" "MaterialCranialDuraFromMain.i1[0]"
		;
connectAttr "MaterialCranialDuraFromMain1.o" "MaterialCranialDuraFromMain.i1[1]"
		;
connectAttr "MaterialCranialDuraBreadth.ocr" "MaterialCranialDuraFromMain0.i1";
connectAttr "MaterialCranialDuraMidline.o1" "MaterialCranialDuraFromMain1.i1";
connectAttr "MaterialCranialDuraFromMain.o1" "MaterialCranialDuraCentralLimit.ipr"
		;
connectAttr "MaterialCranialDuraCentralLimit.opr" "MaterialCranialDuraCentral.v"
		;
connectAttr "MaterialCranialDuraOffshoot0At0.o" "MaterialCranialDuraOffshoot0At.i1[0]"
		;
connectAttr "MaterialCranialDuraLength.ocr" "MaterialCranialDuraOffshoot0At0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0At.o1" "MaterialCranialDuraOffshoot0Fan.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0At.o1" "MaterialCranialDuraOffshoot0Fan.i2"
		;
connectAttr "MaterialCranialDuraOffshoot0Delta0.o" "MaterialCranialDuraOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot0Delta1.o" "MaterialCranialDuraOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot0At.o1" "MaterialCranialDuraOffshoot0Delta0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0Fan.o" "MaterialCranialDuraOffshoot0Delta1.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0Tangent0.o" "MaterialCranialDuraOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot0At.o1" "MaterialCranialDuraOffshoot0Tangent0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0Across0.o" "MaterialCranialDuraOffshoot0Across.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot0Across1.o" "MaterialCranialDuraOffshoot0Across.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot0Across2.o" "MaterialCranialDuraOffshoot0Across.i1[2]"
		;
connectAttr "MaterialCranialDuraFromMain.o1" "MaterialCranialDuraOffshoot0Across0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0Delta.o1" "MaterialCranialDuraOffshoot0Across1.i1"
		;
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraOffshoot0Across2.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0Across.o1" "MaterialCranialDuraOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot0TipLimit.opr" "MaterialCranialDuraOffshoot0Tip.v"
		;
connectAttr "MaterialCranialDuraOffshoot0Tangent.o1" "MaterialCranialDuraOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot0EndLimit.opr" "MaterialCranialDuraOffshoot0End.v"
		;
connectAttr "MaterialCranialDuraOffshoot0Tip.ocr" "MaterialCranialDuraOffshoot0Reach.i1"
		;
connectAttr "MaterialCranialDuraOffshoot0End.ocr" "MaterialCranialDuraOffshoot0Reach.i2"
		;
connectAttr "MaterialCranialDuraOffshoot1At0.o" "MaterialCranialDuraOffshoot1At.i1[0]"
		;
connectAttr "MaterialCranialDuraLength.ocr" "MaterialCranialDuraOffshoot1At0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1At.o1" "MaterialCranialDuraOffshoot1Fan.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1At.o1" "MaterialCranialDuraOffshoot1Fan.i2"
		;
connectAttr "MaterialCranialDuraOffshoot1Delta0.o" "MaterialCranialDuraOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot1Delta1.o" "MaterialCranialDuraOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot1At.o1" "MaterialCranialDuraOffshoot1Delta0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1Fan.o" "MaterialCranialDuraOffshoot1Delta1.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1Tangent0.o" "MaterialCranialDuraOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot1At.o1" "MaterialCranialDuraOffshoot1Tangent0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1Across0.o" "MaterialCranialDuraOffshoot1Across.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot1Across1.o" "MaterialCranialDuraOffshoot1Across.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot1Across2.o" "MaterialCranialDuraOffshoot1Across.i1[2]"
		;
connectAttr "MaterialCranialDuraFromMain.o1" "MaterialCranialDuraOffshoot1Across0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1Delta.o1" "MaterialCranialDuraOffshoot1Across1.i1"
		;
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraOffshoot1Across2.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1Across.o1" "MaterialCranialDuraOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot1TipLimit.opr" "MaterialCranialDuraOffshoot1Tip.v"
		;
connectAttr "MaterialCranialDuraOffshoot1Tangent.o1" "MaterialCranialDuraOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot1EndLimit.opr" "MaterialCranialDuraOffshoot1End.v"
		;
connectAttr "MaterialCranialDuraOffshoot1Tip.ocr" "MaterialCranialDuraOffshoot1Reach.i1"
		;
connectAttr "MaterialCranialDuraOffshoot1End.ocr" "MaterialCranialDuraOffshoot1Reach.i2"
		;
connectAttr "MaterialCranialDuraOffshoot2At0.o" "MaterialCranialDuraOffshoot2At.i1[0]"
		;
connectAttr "MaterialCranialDuraLength.ocr" "MaterialCranialDuraOffshoot2At0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2At.o1" "MaterialCranialDuraOffshoot2Fan.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2At.o1" "MaterialCranialDuraOffshoot2Fan.i2"
		;
connectAttr "MaterialCranialDuraOffshoot2Delta0.o" "MaterialCranialDuraOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot2Delta1.o" "MaterialCranialDuraOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot2At.o1" "MaterialCranialDuraOffshoot2Delta0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2Fan.o" "MaterialCranialDuraOffshoot2Delta1.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2Tangent0.o" "MaterialCranialDuraOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot2At.o1" "MaterialCranialDuraOffshoot2Tangent0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2Across0.o" "MaterialCranialDuraOffshoot2Across.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot2Across1.o" "MaterialCranialDuraOffshoot2Across.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot2Across2.o" "MaterialCranialDuraOffshoot2Across.i1[2]"
		;
connectAttr "MaterialCranialDuraFromMain.o1" "MaterialCranialDuraOffshoot2Across0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2Delta.o1" "MaterialCranialDuraOffshoot2Across1.i1"
		;
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraOffshoot2Across2.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2Across.o1" "MaterialCranialDuraOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot2TipLimit.opr" "MaterialCranialDuraOffshoot2Tip.v"
		;
connectAttr "MaterialCranialDuraOffshoot2Tangent.o1" "MaterialCranialDuraOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot2EndLimit.opr" "MaterialCranialDuraOffshoot2End.v"
		;
connectAttr "MaterialCranialDuraOffshoot2Tip.ocr" "MaterialCranialDuraOffshoot2Reach.i1"
		;
connectAttr "MaterialCranialDuraOffshoot2End.ocr" "MaterialCranialDuraOffshoot2Reach.i2"
		;
connectAttr "MaterialCranialDuraOffshoot3At0.o" "MaterialCranialDuraOffshoot3At.i1[0]"
		;
connectAttr "MaterialCranialDuraLength.ocr" "MaterialCranialDuraOffshoot3At0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3At.o1" "MaterialCranialDuraOffshoot3Fan.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3At.o1" "MaterialCranialDuraOffshoot3Fan.i2"
		;
connectAttr "MaterialCranialDuraOffshoot3Delta0.o" "MaterialCranialDuraOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot3Delta1.o" "MaterialCranialDuraOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot3At.o1" "MaterialCranialDuraOffshoot3Delta0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3Fan.o" "MaterialCranialDuraOffshoot3Delta1.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3Tangent0.o" "MaterialCranialDuraOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot3At.o1" "MaterialCranialDuraOffshoot3Tangent0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3Across0.o" "MaterialCranialDuraOffshoot3Across.i1[0]"
		;
connectAttr "MaterialCranialDuraOffshoot3Across1.o" "MaterialCranialDuraOffshoot3Across.i1[1]"
		;
connectAttr "MaterialCranialDuraOffshoot3Across2.o" "MaterialCranialDuraOffshoot3Across.i1[2]"
		;
connectAttr "MaterialCranialDuraFromMain.o1" "MaterialCranialDuraOffshoot3Across0.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3Delta.o1" "MaterialCranialDuraOffshoot3Across1.i1"
		;
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraOffshoot3Across2.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3Across.o1" "MaterialCranialDuraOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot3TipLimit.opr" "MaterialCranialDuraOffshoot3Tip.v"
		;
connectAttr "MaterialCranialDuraOffshoot3Tangent.o1" "MaterialCranialDuraOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialCranialDuraOffshoot3EndLimit.opr" "MaterialCranialDuraOffshoot3End.v"
		;
connectAttr "MaterialCranialDuraOffshoot3Tip.ocr" "MaterialCranialDuraOffshoot3Reach.i1"
		;
connectAttr "MaterialCranialDuraOffshoot3End.ocr" "MaterialCranialDuraOffshoot3Reach.i2"
		;
connectAttr "MaterialCranialDuraOffshoot0Reach.o" "MaterialCranialDuraFork.i[0]"
		;
connectAttr "MaterialCranialDuraOffshoot1Reach.o" "MaterialCranialDuraFork.i[1]"
		;
connectAttr "MaterialCranialDuraOffshoot2Reach.o" "MaterialCranialDuraFork.i[2]"
		;
connectAttr "MaterialCranialDuraOffshoot3Reach.o" "MaterialCranialDuraFork.i[3]"
		;
connectAttr "MaterialCranialDuraCentral.ocr" "MaterialCranialDuraTree.i[0]";
connectAttr "MaterialCranialDuraFork.o" "MaterialCranialDuraTree.i[1]";
connectAttr "MaterialCranialDuraMembraneMatrix.o" "MaterialCranialDuraMembrane.uv"
		;
connectAttr "MaterialCranialDuraMembraneMatrix.ofs" "MaterialCranialDuraMembrane.fs"
		;
connectAttr "MaterialCranialDuraThreads0.o" "MaterialCranialDuraThreads.i1[0]";
connectAttr "MaterialCranialDuraThreads1.o" "MaterialCranialDuraThreads.i1[1]";
connectAttr "MaterialCranialDuraMembrane.ocr" "MaterialCranialDuraThreads0.i1";
connectAttr "MaterialCranialDuraSurface.ocr" "MaterialCranialDuraThreads1.i1";
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraAdherentLimit.ipr"
		;
connectAttr "MaterialCranialDuraAdherentLimit.opr" "MaterialCranialDuraAdherent.v"
		;
connectAttr "MaterialCranialDuraAdherent.ocr" "MaterialCranialDuraIslands.i1";
connectAttr "MaterialCranialDuraLobularShape.ocr" "MaterialCranialDuraIslands.i2"
		;
connectAttr "MaterialCranialDuraVeil0.o" "MaterialCranialDuraVeil.i1[0]";
connectAttr "MaterialCranialDuraVeil1.o" "MaterialCranialDuraVeil.i1[1]";
connectAttr "MaterialCranialDuraVeil2.o" "MaterialCranialDuraVeil.i1[2]";
connectAttr "MaterialCranialDuraVeil3.o" "MaterialCranialDuraVeil.i1[3]";
connectAttr "MaterialCranialDuraVeil4.o" "MaterialCranialDuraVeil.i1[4]";
connectAttr "MaterialCranialDuraLobularShape.ocr" "MaterialCranialDuraVeil0.i1";
connectAttr "MaterialCranialDuraTree.o" "MaterialCranialDuraVeil1.i1";
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraVeil2.i1";
connectAttr "MaterialCranialDuraThreads.o1" "MaterialCranialDuraVeil3.i1";
connectAttr "MaterialCranialDuraIslands.o" "MaterialCranialDuraVeil4.i1";
connectAttr "MaterialCranialDuraAbove0.o" "MaterialCranialDuraAbove.i1[0]";
connectAttr "MaterialCranialDuraAbove1.o" "MaterialCranialDuraAbove.i1[1]";
connectAttr "MaterialCranialDuraAbove2.o" "MaterialCranialDuraAbove.i1[2]";
connectAttr "MaterialCranialDuraAbove3.o" "MaterialCranialDuraAbove.i1[3]";
connectAttr "MaterialCranialDuraAbove4.o" "MaterialCranialDuraAbove.i1[4]";
connectAttr "MaterialCranialDuraAbove5.o" "MaterialCranialDuraAbove.i1[5]";
connectAttr "MaterialCranialDuraLobularShape.ocr" "MaterialCranialDuraAbove0.i1"
		;
connectAttr "MaterialCranialDuraThreads.o1" "MaterialCranialDuraAbove1.i1";
connectAttr "MaterialCranialDuraCentral.ocr" "MaterialCranialDuraAbove2.i1";
connectAttr "MaterialCranialDuraFork.o" "MaterialCranialDuraAbove3.i1";
connectAttr "MaterialCranialDuraIslands.o" "MaterialCranialDuraAbove4.i1";
connectAttr "MaterialCranialDuraFlank.ocr" "MaterialCranialDuraAbove5.i1";
connectAttr "MaterialCranialDuraWetness0.o" "MaterialCranialDuraWetness.i1[0]";
connectAttr "MaterialCranialDuraWetness1.o" "MaterialCranialDuraWetness.i1[1]";
connectAttr "MaterialCranialDuraWetness2.o" "MaterialCranialDuraWetness.i1[2]";
connectAttr "MaterialCranialDuraWetness3.o" "MaterialCranialDuraWetness.i1[3]";
connectAttr "MaterialCranialDuraWetness4.o" "MaterialCranialDuraWetness.i1[4]";
connectAttr "MaterialCranialDuraLobularShape.ocr" "MaterialCranialDuraWetness0.i1"
		;
connectAttr "MaterialCranialDuraIslets.ocr" "MaterialCranialDuraWetness1.i1";
connectAttr "MaterialCranialDuraThreads.o1" "MaterialCranialDuraWetness2.i1";
connectAttr "MaterialCranialDuraTree.o" "MaterialCranialDuraWetness3.i1";
connectAttr "MaterialCranialDuraAdherent.ocr" "MaterialCranialDuraWetness4.i1";
connectAttr "MaterialCranialDuraVeil.o1" "MaterialCranialDuraColourInputLimit.ipr"
		;
connectAttr "MaterialCranialDuraAbove.o1" "MaterialCranialDuraReliefInputLimit.ipr"
		;
connectAttr "MaterialCranialDuraWetness.o1" "MaterialCranialDuraFinishInputLimit.ipr"
		;
connectAttr "MaterialCranialDuraColourInputLimit.opr" "MaterialCranialDuraBody.v"
		;
connectAttr "MaterialCranialDuraFinishInputLimit.opr" "MaterialCranialDuraFinish.v"
		;
connectAttr "MaterialCranialDuraReliefInputLimit.opr" "MaterialCranialDuraFieldSection.v"
		;
connectAttr "MaterialCranialDuraBody.oc" "MaterialCranialDura.base_color";
connectAttr "MaterialCranialDuraFinish.ocr" "MaterialCranialDura.specular_roughness"
		;
connectAttr "MaterialCranialDuraImpression.o" "MaterialCranialDura.n";
connectAttr "MaterialCranialDuraBody.oc" "MaterialCranialDura.subsurface_color";
connectAttr "MaterialCranialDuraFieldSection.ocr" "MaterialCranialDuraImpression.bv"
		;
connectAttr "MaterialCranialDura.out" "MaterialCranialDuraCasting.ss";
connectAttr "MaterialCranialDuraCouponShape.iog" "MaterialCranialDuraCasting.dsm"
		 -na;
connectAttr "MaterialCranialDuraCasting.msg" "materialInfo11.sg";
connectAttr "polyCube11.out" "polyBevel11.ip";
connectAttr "MaterialCranialDuraCouponShape.wm" "polyBevel11.mp";
connectAttr "MaterialCranialDuraFieldSection.ocr" "MaterialCranialDuraRead.i1x";
connectAttr "MaterialCranialDuraFinish.ocr" "MaterialCranialDuraRead.i1y";
connectAttr "MaterialSplenicCoverBreadthFrame.o" "MaterialSplenicCoverBreadth.uv"
		;
connectAttr "MaterialSplenicCoverBreadthFrame.ofs" "MaterialSplenicCoverBreadth.fs"
		;
connectAttr "MaterialSplenicCoverLengthFrame.o" "MaterialSplenicCoverLength.uv";
connectAttr "MaterialSplenicCoverLengthFrame.ofs" "MaterialSplenicCoverLength.fs"
		;
connectAttr "MaterialSplenicCoverLobularShapeMatrix.o" "MaterialSplenicCoverLobularShape.uv"
		;
connectAttr "MaterialSplenicCoverLobularShapeMatrix.ofs" "MaterialSplenicCoverLobularShape.fs"
		;
connectAttr "MaterialSplenicCoverFlankMatrix.o" "MaterialSplenicCoverFlank.uv";
connectAttr "MaterialSplenicCoverFlankMatrix.ofs" "MaterialSplenicCoverFlank.fs"
		;
connectAttr "MaterialSplenicCoverIsletsMatrix.o" "MaterialSplenicCoverIslets.uv"
		;
connectAttr "MaterialSplenicCoverIsletsMatrix.ofs" "MaterialSplenicCoverIslets.fs"
		;
connectAttr "MaterialSplenicCoverSurfaceMatrix.o" "MaterialSplenicCoverSurface.uv"
		;
connectAttr "MaterialSplenicCoverSurfaceMatrix.ofs" "MaterialSplenicCoverSurface.fs"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverSpineCurveLimit.ipr"
		;
connectAttr "MaterialSplenicCoverSpineCurveLimit.opr" "MaterialSplenicCoverSpineCurve.v"
		;
connectAttr "MaterialSplenicCoverMeander0.o" "MaterialSplenicCoverMeander.i1[0]"
		;
connectAttr "MaterialSplenicCoverMeander1.o" "MaterialSplenicCoverMeander.i1[1]"
		;
connectAttr "MaterialSplenicCoverSpineCurve.ocr" "MaterialSplenicCoverMeander0.i1"
		;
connectAttr "MaterialSplenicCoverLobularShape.ocr" "MaterialSplenicCoverMeander1.i1"
		;
connectAttr "MaterialSplenicCoverMidline0.o" "MaterialSplenicCoverMidline.i1[0]"
		;
connectAttr "MaterialSplenicCoverMidline1.o" "MaterialSplenicCoverMidline.i1[1]"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverMidline0.i1";
connectAttr "MaterialSplenicCoverMeander.o1" "MaterialSplenicCoverMidline1.i1";
connectAttr "MaterialSplenicCoverFromMain0.o" "MaterialSplenicCoverFromMain.i1[0]"
		;
connectAttr "MaterialSplenicCoverFromMain1.o" "MaterialSplenicCoverFromMain.i1[1]"
		;
connectAttr "MaterialSplenicCoverLength.ocr" "MaterialSplenicCoverFromMain0.i1";
connectAttr "MaterialSplenicCoverMidline.o1" "MaterialSplenicCoverFromMain1.i1";
connectAttr "MaterialSplenicCoverFromMain.o1" "MaterialSplenicCoverCentralLimit.ipr"
		;
connectAttr "MaterialSplenicCoverCentralLimit.opr" "MaterialSplenicCoverCentral.v"
		;
connectAttr "MaterialSplenicCoverOffshoot0At0.o" "MaterialSplenicCoverOffshoot0At.i1[0]"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverOffshoot0At0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0At.o1" "MaterialSplenicCoverOffshoot0Fan.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0At.o1" "MaterialSplenicCoverOffshoot0Fan.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot0Delta0.o" "MaterialSplenicCoverOffshoot0Delta.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot0Delta1.o" "MaterialSplenicCoverOffshoot0Delta.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot0At.o1" "MaterialSplenicCoverOffshoot0Delta0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0Fan.o" "MaterialSplenicCoverOffshoot0Delta1.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0Tangent0.o" "MaterialSplenicCoverOffshoot0Tangent.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot0At.o1" "MaterialSplenicCoverOffshoot0Tangent0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0Across0.o" "MaterialSplenicCoverOffshoot0Across.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot0Across1.o" "MaterialSplenicCoverOffshoot0Across.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot0Across2.o" "MaterialSplenicCoverOffshoot0Across.i1[2]"
		;
connectAttr "MaterialSplenicCoverFromMain.o1" "MaterialSplenicCoverOffshoot0Across0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0Delta.o1" "MaterialSplenicCoverOffshoot0Across1.i1"
		;
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverOffshoot0Across2.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0Across.o1" "MaterialSplenicCoverOffshoot0TipLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot0TipLimit.opr" "MaterialSplenicCoverOffshoot0Tip.v"
		;
connectAttr "MaterialSplenicCoverOffshoot0Tangent.o1" "MaterialSplenicCoverOffshoot0EndLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot0EndLimit.opr" "MaterialSplenicCoverOffshoot0End.v"
		;
connectAttr "MaterialSplenicCoverOffshoot0Tip.ocr" "MaterialSplenicCoverOffshoot0Reach.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot0End.ocr" "MaterialSplenicCoverOffshoot0Reach.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot1At0.o" "MaterialSplenicCoverOffshoot1At.i1[0]"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverOffshoot1At0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1At.o1" "MaterialSplenicCoverOffshoot1Fan.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1At.o1" "MaterialSplenicCoverOffshoot1Fan.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot1Delta0.o" "MaterialSplenicCoverOffshoot1Delta.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot1Delta1.o" "MaterialSplenicCoverOffshoot1Delta.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot1At.o1" "MaterialSplenicCoverOffshoot1Delta0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1Fan.o" "MaterialSplenicCoverOffshoot1Delta1.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1Tangent0.o" "MaterialSplenicCoverOffshoot1Tangent.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot1At.o1" "MaterialSplenicCoverOffshoot1Tangent0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1Across0.o" "MaterialSplenicCoverOffshoot1Across.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot1Across1.o" "MaterialSplenicCoverOffshoot1Across.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot1Across2.o" "MaterialSplenicCoverOffshoot1Across.i1[2]"
		;
connectAttr "MaterialSplenicCoverFromMain.o1" "MaterialSplenicCoverOffshoot1Across0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1Delta.o1" "MaterialSplenicCoverOffshoot1Across1.i1"
		;
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverOffshoot1Across2.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1Across.o1" "MaterialSplenicCoverOffshoot1TipLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot1TipLimit.opr" "MaterialSplenicCoverOffshoot1Tip.v"
		;
connectAttr "MaterialSplenicCoverOffshoot1Tangent.o1" "MaterialSplenicCoverOffshoot1EndLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot1EndLimit.opr" "MaterialSplenicCoverOffshoot1End.v"
		;
connectAttr "MaterialSplenicCoverOffshoot1Tip.ocr" "MaterialSplenicCoverOffshoot1Reach.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot1End.ocr" "MaterialSplenicCoverOffshoot1Reach.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot2At0.o" "MaterialSplenicCoverOffshoot2At.i1[0]"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverOffshoot2At0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2At.o1" "MaterialSplenicCoverOffshoot2Fan.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2At.o1" "MaterialSplenicCoverOffshoot2Fan.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot2Delta0.o" "MaterialSplenicCoverOffshoot2Delta.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot2Delta1.o" "MaterialSplenicCoverOffshoot2Delta.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot2At.o1" "MaterialSplenicCoverOffshoot2Delta0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2Fan.o" "MaterialSplenicCoverOffshoot2Delta1.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2Tangent0.o" "MaterialSplenicCoverOffshoot2Tangent.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot2At.o1" "MaterialSplenicCoverOffshoot2Tangent0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2Across0.o" "MaterialSplenicCoverOffshoot2Across.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot2Across1.o" "MaterialSplenicCoverOffshoot2Across.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot2Across2.o" "MaterialSplenicCoverOffshoot2Across.i1[2]"
		;
connectAttr "MaterialSplenicCoverFromMain.o1" "MaterialSplenicCoverOffshoot2Across0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2Delta.o1" "MaterialSplenicCoverOffshoot2Across1.i1"
		;
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverOffshoot2Across2.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2Across.o1" "MaterialSplenicCoverOffshoot2TipLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot2TipLimit.opr" "MaterialSplenicCoverOffshoot2Tip.v"
		;
connectAttr "MaterialSplenicCoverOffshoot2Tangent.o1" "MaterialSplenicCoverOffshoot2EndLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot2EndLimit.opr" "MaterialSplenicCoverOffshoot2End.v"
		;
connectAttr "MaterialSplenicCoverOffshoot2Tip.ocr" "MaterialSplenicCoverOffshoot2Reach.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot2End.ocr" "MaterialSplenicCoverOffshoot2Reach.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot3At0.o" "MaterialSplenicCoverOffshoot3At.i1[0]"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverOffshoot3At0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3At.o1" "MaterialSplenicCoverOffshoot3Fan.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3At.o1" "MaterialSplenicCoverOffshoot3Fan.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot3Delta0.o" "MaterialSplenicCoverOffshoot3Delta.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot3Delta1.o" "MaterialSplenicCoverOffshoot3Delta.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot3At.o1" "MaterialSplenicCoverOffshoot3Delta0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3Fan.o" "MaterialSplenicCoverOffshoot3Delta1.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3Tangent0.o" "MaterialSplenicCoverOffshoot3Tangent.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot3At.o1" "MaterialSplenicCoverOffshoot3Tangent0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3Across0.o" "MaterialSplenicCoverOffshoot3Across.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot3Across1.o" "MaterialSplenicCoverOffshoot3Across.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot3Across2.o" "MaterialSplenicCoverOffshoot3Across.i1[2]"
		;
connectAttr "MaterialSplenicCoverFromMain.o1" "MaterialSplenicCoverOffshoot3Across0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3Delta.o1" "MaterialSplenicCoverOffshoot3Across1.i1"
		;
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverOffshoot3Across2.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3Across.o1" "MaterialSplenicCoverOffshoot3TipLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot3TipLimit.opr" "MaterialSplenicCoverOffshoot3Tip.v"
		;
connectAttr "MaterialSplenicCoverOffshoot3Tangent.o1" "MaterialSplenicCoverOffshoot3EndLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot3EndLimit.opr" "MaterialSplenicCoverOffshoot3End.v"
		;
connectAttr "MaterialSplenicCoverOffshoot3Tip.ocr" "MaterialSplenicCoverOffshoot3Reach.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot3End.ocr" "MaterialSplenicCoverOffshoot3Reach.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot4At0.o" "MaterialSplenicCoverOffshoot4At.i1[0]"
		;
connectAttr "MaterialSplenicCoverBreadth.ocr" "MaterialSplenicCoverOffshoot4At0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4At.o1" "MaterialSplenicCoverOffshoot4Fan.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4At.o1" "MaterialSplenicCoverOffshoot4Fan.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot4Delta0.o" "MaterialSplenicCoverOffshoot4Delta.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot4Delta1.o" "MaterialSplenicCoverOffshoot4Delta.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot4At.o1" "MaterialSplenicCoverOffshoot4Delta0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4Fan.o" "MaterialSplenicCoverOffshoot4Delta1.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4Tangent0.o" "MaterialSplenicCoverOffshoot4Tangent.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot4At.o1" "MaterialSplenicCoverOffshoot4Tangent0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4Across0.o" "MaterialSplenicCoverOffshoot4Across.i1[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot4Across1.o" "MaterialSplenicCoverOffshoot4Across.i1[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot4Across2.o" "MaterialSplenicCoverOffshoot4Across.i1[2]"
		;
connectAttr "MaterialSplenicCoverFromMain.o1" "MaterialSplenicCoverOffshoot4Across0.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4Delta.o1" "MaterialSplenicCoverOffshoot4Across1.i1"
		;
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverOffshoot4Across2.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4Across.o1" "MaterialSplenicCoverOffshoot4TipLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot4TipLimit.opr" "MaterialSplenicCoverOffshoot4Tip.v"
		;
connectAttr "MaterialSplenicCoverOffshoot4Tangent.o1" "MaterialSplenicCoverOffshoot4EndLimit.ipr"
		;
connectAttr "MaterialSplenicCoverOffshoot4EndLimit.opr" "MaterialSplenicCoverOffshoot4End.v"
		;
connectAttr "MaterialSplenicCoverOffshoot4Tip.ocr" "MaterialSplenicCoverOffshoot4Reach.i1"
		;
connectAttr "MaterialSplenicCoverOffshoot4End.ocr" "MaterialSplenicCoverOffshoot4Reach.i2"
		;
connectAttr "MaterialSplenicCoverOffshoot0Reach.o" "MaterialSplenicCoverFork.i[0]"
		;
connectAttr "MaterialSplenicCoverOffshoot1Reach.o" "MaterialSplenicCoverFork.i[1]"
		;
connectAttr "MaterialSplenicCoverOffshoot2Reach.o" "MaterialSplenicCoverFork.i[2]"
		;
connectAttr "MaterialSplenicCoverOffshoot3Reach.o" "MaterialSplenicCoverFork.i[3]"
		;
connectAttr "MaterialSplenicCoverOffshoot4Reach.o" "MaterialSplenicCoverFork.i[4]"
		;
connectAttr "MaterialSplenicCoverCentral.ocr" "MaterialSplenicCoverTree.i[0]";
connectAttr "MaterialSplenicCoverFork.o" "MaterialSplenicCoverTree.i[1]";
connectAttr "MaterialSplenicCoverMembraneMatrix.o" "MaterialSplenicCoverMembrane.uv"
		;
connectAttr "MaterialSplenicCoverMembraneMatrix.ofs" "MaterialSplenicCoverMembrane.fs"
		;
connectAttr "MaterialSplenicCoverThreads0.o" "MaterialSplenicCoverThreads.i1[0]"
		;
connectAttr "MaterialSplenicCoverThreads1.o" "MaterialSplenicCoverThreads.i1[1]"
		;
connectAttr "MaterialSplenicCoverMembrane.ocr" "MaterialSplenicCoverThreads0.i1"
		;
connectAttr "MaterialSplenicCoverSurface.ocr" "MaterialSplenicCoverThreads1.i1";
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverAdherentLimit.ipr"
		;
connectAttr "MaterialSplenicCoverAdherentLimit.opr" "MaterialSplenicCoverAdherent.v"
		;
connectAttr "MaterialSplenicCoverAdherent.ocr" "MaterialSplenicCoverIslands.i1";
connectAttr "MaterialSplenicCoverLobularShape.ocr" "MaterialSplenicCoverIslands.i2"
		;
connectAttr "MaterialSplenicCoverVeil0.o" "MaterialSplenicCoverVeil.i1[0]";
connectAttr "MaterialSplenicCoverVeil1.o" "MaterialSplenicCoverVeil.i1[1]";
connectAttr "MaterialSplenicCoverVeil2.o" "MaterialSplenicCoverVeil.i1[2]";
connectAttr "MaterialSplenicCoverVeil3.o" "MaterialSplenicCoverVeil.i1[3]";
connectAttr "MaterialSplenicCoverVeil4.o" "MaterialSplenicCoverVeil.i1[4]";
connectAttr "MaterialSplenicCoverLobularShape.ocr" "MaterialSplenicCoverVeil0.i1"
		;
connectAttr "MaterialSplenicCoverTree.o" "MaterialSplenicCoverVeil1.i1";
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverVeil2.i1";
connectAttr "MaterialSplenicCoverThreads.o1" "MaterialSplenicCoverVeil3.i1";
connectAttr "MaterialSplenicCoverIslands.o" "MaterialSplenicCoverVeil4.i1";
connectAttr "MaterialSplenicCoverAbove0.o" "MaterialSplenicCoverAbove.i1[0]";
connectAttr "MaterialSplenicCoverAbove1.o" "MaterialSplenicCoverAbove.i1[1]";
connectAttr "MaterialSplenicCoverAbove2.o" "MaterialSplenicCoverAbove.i1[2]";
connectAttr "MaterialSplenicCoverAbove3.o" "MaterialSplenicCoverAbove.i1[3]";
connectAttr "MaterialSplenicCoverAbove4.o" "MaterialSplenicCoverAbove.i1[4]";
connectAttr "MaterialSplenicCoverAbove5.o" "MaterialSplenicCoverAbove.i1[5]";
connectAttr "MaterialSplenicCoverLobularShape.ocr" "MaterialSplenicCoverAbove0.i1"
		;
connectAttr "MaterialSplenicCoverThreads.o1" "MaterialSplenicCoverAbove1.i1";
connectAttr "MaterialSplenicCoverCentral.ocr" "MaterialSplenicCoverAbove2.i1";
connectAttr "MaterialSplenicCoverFork.o" "MaterialSplenicCoverAbove3.i1";
connectAttr "MaterialSplenicCoverIslands.o" "MaterialSplenicCoverAbove4.i1";
connectAttr "MaterialSplenicCoverFlank.ocr" "MaterialSplenicCoverAbove5.i1";
connectAttr "MaterialSplenicCoverWetness0.o" "MaterialSplenicCoverWetness.i1[0]"
		;
connectAttr "MaterialSplenicCoverWetness1.o" "MaterialSplenicCoverWetness.i1[1]"
		;
connectAttr "MaterialSplenicCoverWetness2.o" "MaterialSplenicCoverWetness.i1[2]"
		;
connectAttr "MaterialSplenicCoverWetness3.o" "MaterialSplenicCoverWetness.i1[3]"
		;
connectAttr "MaterialSplenicCoverWetness4.o" "MaterialSplenicCoverWetness.i1[4]"
		;
connectAttr "MaterialSplenicCoverLobularShape.ocr" "MaterialSplenicCoverWetness0.i1"
		;
connectAttr "MaterialSplenicCoverIslets.ocr" "MaterialSplenicCoverWetness1.i1";
connectAttr "MaterialSplenicCoverThreads.o1" "MaterialSplenicCoverWetness2.i1";
connectAttr "MaterialSplenicCoverTree.o" "MaterialSplenicCoverWetness3.i1";
connectAttr "MaterialSplenicCoverAdherent.ocr" "MaterialSplenicCoverWetness4.i1"
		;
connectAttr "MaterialSplenicCoverVeil.o1" "MaterialSplenicCoverColourInputLimit.ipr"
		;
connectAttr "MaterialSplenicCoverAbove.o1" "MaterialSplenicCoverReliefInputLimit.ipr"
		;
connectAttr "MaterialSplenicCoverWetness.o1" "MaterialSplenicCoverFinishInputLimit.ipr"
		;
connectAttr "MaterialSplenicCoverColourInputLimit.opr" "MaterialSplenicCoverBody.v"
		;
connectAttr "MaterialSplenicCoverFinishInputLimit.opr" "MaterialSplenicCoverFinish.v"
		;
connectAttr "MaterialSplenicCoverReliefInputLimit.opr" "MaterialSplenicCoverFieldSection.v"
		;
connectAttr "MaterialSplenicCoverBody.oc" "MaterialSplenicCover.base_color";
connectAttr "MaterialSplenicCoverFinish.ocr" "MaterialSplenicCover.specular_roughness"
		;
connectAttr "MaterialSplenicCoverImpression.o" "MaterialSplenicCover.n";
connectAttr "MaterialSplenicCoverBody.oc" "MaterialSplenicCover.subsurface_color"
		;
connectAttr "MaterialSplenicCoverBody.oc" "MaterialSplenicCover.transmission_color"
		;
connectAttr "MaterialSplenicCoverFieldSection.ocr" "MaterialSplenicCoverImpression.bv"
		;
connectAttr "MaterialSplenicCover.out" "MaterialSplenicCoverCasting.ss";
connectAttr "MaterialSplenicCoverCouponShape.iog" "MaterialSplenicCoverCasting.dsm"
		 -na;
connectAttr "MaterialSplenicCoverCasting.msg" "materialInfo12.sg";
connectAttr "polyCube12.out" "polyBevel12.ip";
connectAttr "MaterialSplenicCoverCouponShape.wm" "polyBevel12.mp";
connectAttr "MaterialSplenicCoverFieldSection.ocr" "MaterialSplenicCoverRead.i1x"
		;
connectAttr "MaterialSplenicCoverFinish.ocr" "MaterialSplenicCoverRead.i1y";
connectAttr "MaterialGutVeilCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialGutBeadsCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialVentricularVeilCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCoronaryBedCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialPleuralLustreCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCostalFaceCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialAlveolarCutCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialPortalVeilCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialRenalCapsuleCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCorticalPiaCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCranialDuraCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSplenicCoverCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialGutVeil.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialGutBeads.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialVentricularVeil.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCoronaryBed.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialPleuralLustre.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCostalFace.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialAlveolarCut.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialPortalVeil.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialRenalCapsule.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCorticalPia.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCranialDura.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSplenicCover.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialGutVeilBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilLengthFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilFlankMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilIsletsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilSurfaceMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilSpineCurveLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilMeander0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilMeander1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilMidline0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilMidline1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilFromMain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilFromMain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilFromMain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilCentralLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot0At.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilOffshoot0At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot0Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot0Delta.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0Across.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot0Reach.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot1At.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilOffshoot1At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot1Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot1Delta.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1Across.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot1Reach.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot2At.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilOffshoot2At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot2Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot2Delta.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2Across.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot2Reach.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot3At.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilOffshoot3At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot3Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot3Delta.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3Across.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot3Reach.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot4At.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilOffshoot4At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot4Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot4Delta.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4Across.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot4Reach.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot5At.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilOffshoot5At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot5Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot5Delta.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilOffshoot5Delta0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot5Delta1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot5Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5Across.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutVeilOffshoot5Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilOffshoot5Reach.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilMembraneMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilThreads0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilThreads1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAdherentLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutVeilIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilWetness0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilWetness1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilWetness2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilWetness3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilWetness4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutVeilImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutVeilRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsFlankMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsIsletsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsSurfaceMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsMeander0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsMeander1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsMidline0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsMidline1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsFromMain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsFromMain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsFromMain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsCentralLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot0At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot0At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot0Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot0Delta.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot0Reach.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot1At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot1At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot1Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot1Delta.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot1Reach.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot2At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot2At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot2Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot2Delta.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot2Reach.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot3At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot3At0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot3Fan.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsOffshoot3Delta.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsOffshoot3Reach.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsMembraneMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialGutBeadsThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsThreads0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsThreads1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAdherentLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialGutBeadsIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsWetness0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsWetness1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsWetness2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsWetness3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsWetness4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialGutBeadsImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialGutBeadsRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialVentricularVeilBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilFlankMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilMeander.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialVentricularVeilMeander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilMeander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilMidline.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialVentricularVeilMidline0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilMidline1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilFromMain.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilFromMain0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilFromMain1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilFork.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilTree.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilThreads.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialVentricularVeilThreads0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilThreads1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilIslands.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialVentricularVeilVeil.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilVeil0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilVeil1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilVeil2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilVeil3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilVeil4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilAbove5.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialVentricularVeilWetness.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialVentricularVeilWetness0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilWetness1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilWetness2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilWetness3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilWetness4.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialVentricularVeilRead.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedFlankMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot5At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot5Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCoronaryBedOffshoot6At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedOffshoot6Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCoronaryBedWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCoronaryBedImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCoronaryBedRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreFlankMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreMeander.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreMidline.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreFromMain0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPleuralLustreFromMain1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPleuralLustreCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot5Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreOffshoot6Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreThreads.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreIslands.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPleuralLustreAbove0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreAbove1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreAbove2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreAbove3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreAbove4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreAbove5.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreWetness.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPleuralLustreColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPleuralLustreRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceFlankMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceIsletsMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceMeander0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceMeander1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceMidline0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceMidline1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceFromMain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceCentralLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot0At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceOffshoot0At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot0Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceOffshoot1At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot1Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceOffshoot2At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot2Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceOffshoot3At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot3Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceOffshoot4At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot4Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCostalFaceOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceThreads0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceThreads1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceWetness0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceWetness1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceWetness2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceWetness3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceWetness4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCostalFaceColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCostalFaceImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCostalFaceRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutFlankMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialAlveolarCutOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutAirPocketsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutOpen.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutOpen0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutOpen1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutOpen2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutBags.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutBags0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutBags1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutBags2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutShadows.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutShadows0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutShadows1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutShadows2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutShadows3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialAlveolarCutWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialAlveolarCutImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialAlveolarCutRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilFlankMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilIsletsMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilMeander0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilMeander1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilMidline0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilMidline1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilFromMain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilCentralLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot0At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilOffshoot0At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot0Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilOffshoot1At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot1Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilOffshoot2At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot2Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3At.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilOffshoot3At0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot3Fan.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPortalVeilOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilThreads0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilThreads1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilWetness0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilWetness1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilWetness2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilWetness3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilWetness4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPortalVeilColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPortalVeilImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPortalVeilRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleFlankMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleMeander.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleMidline.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleThreads.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleIslands.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRenalCapsuleWetness.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRenalCapsuleColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRenalCapsuleImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialRenalCapsuleRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaFlankMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot5At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot5Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot6At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot6Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCorticalPiaOffshoot7At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaOffshoot7Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCorticalPiaWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCorticalPiaImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCorticalPiaRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCranialDuraLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraFlankMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCranialDuraIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraMeander.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraMidline.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCranialDuraOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCranialDuraOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCranialDuraOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3At.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCranialDuraOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraIslands.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraWetness.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCranialDuraWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCranialDuraImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCranialDuraRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverLobularShapeMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverFlankMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverIsletsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverSurfaceMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverSpineCurveLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverMeander.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverMeander0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverMeander1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverMidline.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverMidline0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverMidline1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverFromMain.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverFromMain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverFromMain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverCentralLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot0Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot1Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot2Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot3Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4At.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4At0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Fan.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Delta.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Delta0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Delta1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Tangent.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Tangent0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Across.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Across0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Across1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Across2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4TipLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4EndLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverOffshoot4Reach.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverTree.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverMembraneMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverThreads.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverAdherentLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverIslands.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverVeil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverVeil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverVeil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverVeil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverVeil3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverVeil4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverAbove5.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSplenicCoverWetness.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverWetness0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverWetness1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverWetness2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverWetness3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverWetness4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSplenicCoverColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSplenicCoverImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSplenicCoverRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "MaterialGutVeilBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot4Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot4End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot5Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilOffshoot5End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutVeilFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialGutBeadsFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilLobularShape.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilSpineCurve.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialVentricularVeilCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilOffshoot0Tip.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot0End.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot1Tip.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot1End.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot2Tip.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot2End.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot3Tip.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot3End.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot4Tip.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilOffshoot4End.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialVentricularVeilMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialVentricularVeilFieldSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialCoronaryBedBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot4Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot4End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot5Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot5End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot6Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedOffshoot6End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCoronaryBedFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreLobularShape.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreOffshoot0Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot0End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot1Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot1End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot2Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot2End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot3Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot3End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot4Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot4End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot5Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot5End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot6Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreOffshoot6End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPleuralLustreMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPleuralLustreFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCostalFaceBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot4Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceOffshoot4End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCostalFaceFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot4Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutOffshoot4End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutAirPockets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialAlveolarCutFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPortalVeilFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleLobularShape.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleOffshoot0Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot0End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot1Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot1End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot2Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot2End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot3Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot3End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot4Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleOffshoot4End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRenalCapsuleMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRenalCapsuleFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCorticalPiaBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot4Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot4End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot5Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot5End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot6Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot6End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot7Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaOffshoot7End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCorticalPiaFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraLobularShape.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot0Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot0End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot1Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot1End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot2Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot2End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot3Tip.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraOffshoot3End.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCranialDuraFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverLobularShape.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverFlank.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverIslets.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverSurface.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverSpineCurve.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverCentral.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverOffshoot0Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot0End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot1Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot1End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot2Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot2End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot3Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot3End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot4Tip.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverOffshoot4End.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSplenicCoverMembrane.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverAdherent.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSplenicCoverFieldSection.msg" ":defaultTextureList1.tx" -na
		;
// End of Serosa.ma
