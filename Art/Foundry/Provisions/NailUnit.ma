//Maya ASCII 2027ff03 scene
//Name: NailUnit.ma
//Last modified: Wed, Dec 16, 2026 10:48:53 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "53BFEE81-2944-28F3-E5ED-319FE6E7BDE1";
createNode transform -s -n "persp";
	rename -uid "72B69A78-6349-3E01-7EEC-1CB6AFC9ECC5";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "6BA12F00-994C-E69A-0840-F4BEC23D3EF3";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "9C656827-F847-2336-13DE-C6B0A7739E9D";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "C8138D61-BB49-170D-25D2-0294092FD726";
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
	rename -uid "13BE40E4-FF4F-A633-6A16-42BE44A4E760";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "415E948B-7E45-E07D-B653-EFA751ADF7BE";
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
	rename -uid "EAC3E1C7-1C48-82C9-728F-979A46B4D2FB";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "357CE349-024D-77C4-D518-2A8EE739DB22";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "MaterialDigitBedCoupon";
	rename -uid "44507681-144A-4A9A-C589-FAB6CCBC7B5E";
	setAttr ".t" -type "double3" 0 -0.19151 0 ;
createNode mesh -n "MaterialDigitBedCouponShape" -p "MaterialDigitBedCoupon";
	rename -uid "47B485A5-6D4D-9FA1-CF0A-46913C24A895";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialDigitPlateCoupon";
	rename -uid "15A4F37F-6B4A-33F5-8CD5-C89FBDC0F535";
	setAttr ".t" -type "double3" 95 -0.19151 0 ;
createNode mesh -n "MaterialDigitPlateCouponShape" -p "MaterialDigitPlateCoupon";
	rename -uid "A93F5EB9-9B49-22AF-43E6-AC868FFA5DB5";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialSmallDigitBedCoupon";
	rename -uid "1F109805-1E4B-8266-1976-9FB540E32114";
	setAttr ".t" -type "double3" 190 -0.1034 0 ;
createNode mesh -n "MaterialSmallDigitBedCouponShape" -p "MaterialSmallDigitBedCoupon";
	rename -uid "67972ED0-C644-FCF0-84AE-018708D8AADB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialSmallDigitPlateCoupon";
	rename -uid "A6061A37-654C-01D5-895C-1D9BB3221A9A";
	setAttr ".t" -type "double3" 285 -0.1034 0 ;
createNode mesh -n "MaterialSmallDigitPlateCouponShape" -p "MaterialSmallDigitPlateCoupon";
	rename -uid "7D1161F6-5C42-333C-7E3B-D68A31CBA38A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialToeDigitBedCoupon";
	rename -uid "4240E9AE-4147-CF08-A8D6-1D9D60E5E118";
	setAttr ".t" -type "double3" 380 -0.20393999999999998 0 ;
createNode mesh -n "MaterialToeDigitBedCouponShape" -p "MaterialToeDigitBedCoupon";
	rename -uid "A9F0B2A4-3F40-C144-3841-DF8F1030DAC7";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode transform -n "MaterialToeDigitPlateCoupon";
	rename -uid "3C71590C-2941-5E6C-A2AA-D8B6483DB6DC";
	setAttr ".t" -type "double3" 475 -0.20393999999999998 0 ;
createNode mesh -n "MaterialToeDigitPlateCouponShape" -p "MaterialToeDigitPlateCoupon";
	rename -uid "44500545-6740-E7FD-7F70-F895E4FF42A2";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
	setAttr ".ai_opaque" no;
createNode lightLinker -s -n "lightLinker1";
	rename -uid "7761C2FC-7D47-48DB-104E-95A47A6354C9";
	setAttr -s 8 ".lnk";
	setAttr -s 8 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "D412C5E8-564D-E761-3260-0B80B0C28EE7";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "C689597F-3048-6852-778E-9F978515154F";
createNode displayLayerManager -n "layerManager";
	rename -uid "CC090628-7A45-930A-9EA8-2984E5398A4D";
createNode displayLayer -n "defaultLayer";
	rename -uid "B30D9031-304F-7D88-05EA-308501D58C7A";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "4C86B6F5-7744-4BFA-C9B0-91933A368183";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "42F87B2E-5B4C-A924-7BA5-3AB7B08BF77A";
	setAttr ".g" yes;
createNode ramp -n "MaterialDigitBedBreadth";
	rename -uid "6973EFC4-0C4B-8AB4-89E0-ABA2A00050DB";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialDigitBedBreadthFrame";
	rename -uid "9216856F-3C44-FBFD-7839-C6B7C0403416";
createNode ramp -n "MaterialDigitBedLength";
	rename -uid "FED51B13-F44B-54FA-625E-EC96C315EA55";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialDigitBedLengthFrame";
	rename -uid "8553D768-AD4A-CC69-7814-0E893C933FFF";
createNode noise -n "MaterialDigitBedVascular";
	rename -uid "69542D8B-8342-CF32-0244-BC9CEFC55FBD";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDigitBedVascularMatrix";
	rename -uid "55BDD4D8-C046-D013-92D8-03BD39F7BBBC";
	setAttr ".of" -type "float2" 0.30032349 0.9536438 ;
	setAttr ".r" 2.1;
createNode noise -n "MaterialDigitBedBasalMelanin";
	rename -uid "EFF5394E-3741-C513-61CC-11BE2E654067";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.86000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDigitBedBasalMelaninMatrix";
	rename -uid "58B8231A-6941-C528-9681-739C44689046";
	setAttr ".re" -type "float2" 19 16 ;
	setAttr ".of" -type "float2" 0.2071991 0.53761292 ;
createNode noise -n "MaterialDigitBedDriftTension";
	rename -uid "D6F5C444-5A48-7D2D-F905-7FBC420879D2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDigitBedDriftTensionMatrix";
	rename -uid "E36CC424-F840-9BC8-AFE3-608F710C3DDB";
	setAttr ".of" -type "float2" 0.75093079 0.54577637 ;
	setAttr ".r" 2.1;
createNode noise -n "MaterialDigitBedCorneum";
	rename -uid "D2EF00C2-7842-0170-6E77-7ABACEE23B00";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDigitBedCorneumMatrix";
	rename -uid "42070AF0-8E4B-476A-06F3-9A8671885967";
	setAttr ".re" -type "float2" 101 92 ;
	setAttr ".of" -type "float2" 0.65022278 0.71833801 ;
createNode noise -n "MaterialDigitBedLay";
	rename -uid "EF763AB3-404E-6C1E-6A97-4CAFEB1E3515";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDigitBedLayMatrix";
	rename -uid "55F0ECE7-5B48-8985-4E20-718FD4AC50E9";
	setAttr ".re" -type "float2" 111 56 ;
	setAttr ".of" -type "float2" 0.9030304 0.51197815 ;
	setAttr ".r" 16.1;
createNode plusMinusAverage -n "MaterialDigitBedArch";
	rename -uid "1E515AFA-0B4D-E717-2A0C-E78CCE692F30";
	setAttr -s 2 ".i1[1]"  -0.5;
createNode multDL -n "MaterialDigitBedArch0";
	rename -uid "E567BE6A-1F4F-5D30-3242-77B8CAFBB748";
	setAttr ".i2" 1;
createNode multDL -n "MaterialDigitBedArchCurve";
	rename -uid "4B5280E0-C544-957D-9B07-7CB9BBD70B68";
createNode plusMinusAverage -n "MaterialDigitBedDistal";
	rename -uid "CEDD13A0-4147-AD91-B261-FA8CF2DC908E";
	setAttr -s 4 ".i1[3]"  0;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDigitBedDistal0";
	rename -uid "D32C8715-E148-231A-7A63-07A379B33DD1";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialDigitBedDistal1";
	rename -uid "BB0A99C1-2845-8E88-6534-0E8236CDA816";
	setAttr ".i2" 0.512;
createNode multDL -n "MaterialDigitBedDistal2";
	rename -uid "0881B173-9346-D18A-13AF-2188879034B1";
	setAttr ".i2" 0.066;
createNode plusMinusAverage -n "MaterialDigitBedPlateGrowth";
	rename -uid "577700F6-D64C-B32E-0603-A3B9EF2D8B8D";
	setAttr -s 4 ".i1[3]"  0.026000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDigitBedPlateGrowth0";
	rename -uid "D5E6CFDF-BE41-1A26-D3F3-6480E502A308";
	setAttr ".i2" 0.926;
createNode multDL -n "MaterialDigitBedPlateGrowth1";
	rename -uid "3EF4DF03-1542-8E69-D6B8-A4B03C7FAB3A";
	setAttr ".i2" 0.043;
createNode multDL -n "MaterialDigitBedPlateGrowth2";
	rename -uid "97199597-9A4F-171E-379A-DBB0FE2FEBF9";
	setAttr ".i2" 0.009;
createNode clamp -n "MaterialDigitBedLongFlutesLimit";
	rename -uid "6FB2534F-5D48-CCD6-37C6-A68B9D2B888D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedLongFlutes";
	rename -uid "CC0AA2DF-E840-C848-3CA7-18A141AE7693";
	setAttr ".in" 2;
	setAttr -s 147 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.016134530305862427;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.019956614822149277;
	setAttr ".cel[2].ec" -type "float3" 0.59327608 0.59327608 0.59327608 ;
	setAttr ".cel[3].ep" 0.021396100521087646;
	setAttr ".cel[3].ec" -type "float3" 0.79103476 0.79103476 0.79103476 ;
	setAttr ".cel[4].ep" 0.023083774372935295;
	setAttr ".cel[4].ec" -type "float3" 0.50626224 0.50626224 0.50626224 ;
	setAttr ".cel[5].ep" 0.02720368281006813;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.045711047947406769;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.049108479171991348;
	setAttr ".cel[7].ec" -type "float3" 0.56874251 0.56874251 0.56874251 ;
	setAttr ".cel[8].ep" 0.050388030707836151;
	setAttr ".cel[8].ec" -type "float3" 0.75832337 0.75832337 0.75832337 ;
	setAttr ".cel[9].ep" 0.051888193935155869;
	setAttr ".cel[9].ec" -type "float3" 0.48532695 0.48532695 0.48532695 ;
	setAttr ".cel[10].ep" 0.055550359189510345;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.079002171754837036;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.083522260189056396;
	setAttr ".cel[12].ec" -type "float3" 0.59535021 0.59535021 0.59535021 ;
	setAttr ".cel[13].ep" 0.085224635899066925;
	setAttr ".cel[13].ec" -type "float3" 0.79380029 0.79380029 0.79380029 ;
	setAttr ".cel[14].ep" 0.087220519781112671;
	setAttr ".cel[14].ec" -type "float3" 0.5080322 0.5080322 0.5080322 ;
	setAttr ".cel[15].ep" 0.092092826962471008;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.11819111555814743;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.12239905446767807;
	setAttr ".cel[17].ec" -type "float3" 0.69027096 0.69027096 0.69027096 ;
	setAttr ".cel[18].ep" 0.12398386001586914;
	setAttr ".cel[18].ec" -type "float3" 0.92036122 0.92036122 0.92036122 ;
	setAttr ".cel[19].ep" 0.12584191560745239;
	setAttr ".cel[19].ec" -type "float3" 0.58903122 0.58903122 0.58903122 ;
	setAttr ".cel[20].ep" 0.13037773966789246;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.14928217232227325;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.15375876426696777;
	setAttr ".cel[22].ec" -type "float3" 0.70435351 0.70435351 0.70435351 ;
	setAttr ".cel[23].ep" 0.15544474124908447;
	setAttr ".cel[23].ec" -type "float3" 0.93913805 0.93913805 0.93913805 ;
	setAttr ".cel[24].ep" 0.15742142498493195;
	setAttr ".cel[24].ec" -type "float3" 0.60104835 0.60104835 0.60104835 ;
	setAttr ".cel[25].ep" 0.16224682331085205;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.18434420228004456;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.18903960287570953;
	setAttr ".cel[27].ec" -type "float3" 0.61018729 0.61018729 0.61018729 ;
	setAttr ".cel[28].ep" 0.1908079981803894;
	setAttr ".cel[28].ec" -type "float3" 0.81358308 0.81358308 0.81358308 ;
	setAttr ".cel[29].ep" 0.19288130104541779;
	setAttr ".cel[29].ec" -type "float3" 0.52069318 0.52069318 0.52069318 ;
	setAttr ".cel[30].ep" 0.19794256985187531;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.21900488436222076;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.22308571636676788;
	setAttr ".cel[32].ec" -type "float3" 0.53621179 0.53621179 0.53621179 ;
	setAttr ".cel[33].ep" 0.22462265193462372;
	setAttr ".cel[33].ec" -type "float3" 0.71494907 0.71494907 0.71494907 ;
	setAttr ".cel[34].ep" 0.22642457485198975;
	setAttr ".cel[34].ec" -type "float3" 0.45756739 0.45756739 0.45756739 ;
	setAttr ".cel[35].ep" 0.23082339763641357;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.25211486220359802;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.25620570778846741;
	setAttr ".cel[37].ec" -type "float3" 0.63159245 0.63159245 0.63159245 ;
	setAttr ".cel[38].ep" 0.25774642825126648;
	setAttr ".cel[38].ec" -type "float3" 0.84212333 0.84212333 0.84212333 ;
	setAttr ".cel[39].ep" 0.25955274701118469;
	setAttr ".cel[39].ec" -type "float3" 0.53895891 0.53895891 0.53895891 ;
	setAttr ".cel[40].ep" 0.26396235823631287;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.28823399543762207;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.2931438684463501;
	setAttr ".cel[42].ec" -type "float3" 0.71406239 0.71406239 0.71406239 ;
	setAttr ".cel[43].ep" 0.29499304294586182;
	setAttr ".cel[43].ec" -type "float3" 0.95208317 0.95208317 0.95208317 ;
	setAttr ".cel[44].ep" 0.29716101288795471;
	setAttr ".cel[44].ec" -type "float3" 0.60933328 0.60933328 0.60933328 ;
	setAttr ".cel[45].ep" 0.30245348811149597;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.32826998829841614;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.33137950301170349;
	setAttr ".cel[47].ec" -type "float3" 0.63639164 0.63639164 0.63639164 ;
	setAttr ".cel[48].ep" 0.33255061507225037;
	setAttr ".cel[48].ec" -type "float3" 0.84852219 0.84852219 0.84852219 ;
	setAttr ".cel[49].ep" 0.33392363786697388;
	setAttr ".cel[49].ec" -type "float3" 0.54305422 0.54305422 0.54305422 ;
	setAttr ".cel[50].ep" 0.33727547526359558;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.35519522428512573;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.36018836498260498;
	setAttr ".cel[52].ec" -type "float3" 0.72062057 0.72062057 0.72062057 ;
	setAttr ".cel[53].ep" 0.36206889152526855;
	setAttr ".cel[53].ec" -type "float3" 0.96082741 0.96082741 0.96082741 ;
	setAttr ".cel[54].ep" 0.36427363753318787;
	setAttr ".cel[54].ec" -type "float3" 0.61492956 0.61492956 0.61492956 ;
	setAttr ".cel[55].ep" 0.36965584754943848;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.38982954621315002;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.39423865079879761;
	setAttr ".cel[57].ec" -type "float3" 0.72300071 0.72300071 0.72300071 ;
	setAttr ".cel[58].ep" 0.3958992063999176;
	setAttr ".cel[58].ec" -type "float3" 0.96400094 0.96400094 0.96400094 ;
	setAttr ".cel[59].ep" 0.39784610271453857;
	setAttr ".cel[59].ec" -type "float3" 0.61696059 0.61696059 0.61696059 ;
	setAttr ".cel[60].ep" 0.40259876847267151;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.42548099160194397;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.42887508869171143;
	setAttr ".cel[62].ec" -type "float3" 0.69150114 0.69150114 0.69150114 ;
	setAttr ".cel[63].ep" 0.43015336990356445;
	setAttr ".cel[63].ec" -type "float3" 0.92200148 0.92200148 0.92200148 ;
	setAttr ".cel[64].ep" 0.43165206909179688;
	setAttr ".cel[64].ec" -type "float3" 0.59008098 0.59008098 0.59008098 ;
	setAttr ".cel[65].ep" 0.43531063199043274;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.4623456597328186;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.46609047055244446;
	setAttr ".cel[67].ec" -type "float3" 0.53980267 0.53980267 0.53980267 ;
	setAttr ".cel[68].ep" 0.46750083565711975;
	setAttr ".cel[68].ec" -type "float3" 0.71973687 0.71973687 0.71973687 ;
	setAttr ".cel[69].ep" 0.46915438771247864;
	setAttr ".cel[69].ec" -type "float3" 0.46063158 0.46063158 0.46063158 ;
	setAttr ".cel[70].ep" 0.47319099307060242;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.49440473318099976;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.49824315309524536;
	setAttr ".cel[72].ec" -type "float3" 0.58145994 0.58145994 0.58145994 ;
	setAttr ".cel[73].ep" 0.49968880414962769;
	setAttr ".cel[73].ec" -type "float3" 0.77527994 0.77527994 0.77527994 ;
	setAttr ".cel[74].ep" 0.50138366222381592;
	setAttr ".cel[74].ec" -type "float3" 0.49617916 0.49617916 0.49617916 ;
	setAttr ".cel[75].ep" 0.50552117824554443;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.52899426221847534;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.53376895189285278;
	setAttr ".cel[77].ec" -type "float3" 0.65586138 0.65586138 0.65586138 ;
	setAttr ".cel[78].ep" 0.53556722402572632;
	setAttr ".cel[78].ec" -type "float3" 0.87448186 0.87448186 0.87448186 ;
	setAttr ".cel[79].ep" 0.53767549991607666;
	setAttr ".cel[79].ec" -type "float3" 0.55966836 0.55966836 0.55966836 ;
	setAttr ".cel[80].ep" 0.54282224178314209;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.56172233819961548;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.56467545032501221;
	setAttr ".cel[82].ec" -type "float3" 0.58962035 0.58962035 0.58962035 ;
	setAttr ".cel[83].ep" 0.565787672996521;
	setAttr ".cel[83].ec" -type "float3" 0.78616053 0.78616053 0.78616053 ;
	setAttr ".cel[84].ep" 0.56709170341491699;
	setAttr ".cel[84].ec" -type "float3" 0.50314271 0.50314271 0.50314271 ;
	setAttr ".cel[85].ep" 0.5702749490737915;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.60069096088409424;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.60381424427032471;
	setAttr ".cel[87].ec" -type "float3" 0.51068974 0.51068974 0.51068974 ;
	setAttr ".cel[88].ep" 0.60499054193496704;
	setAttr ".cel[88].ec" -type "float3" 0.68091965 0.68091965 0.68091965 ;
	setAttr ".cel[89].ep" 0.60636967420578003;
	setAttr ".cel[89].ec" -type "float3" 0.4357886 0.4357886 0.4357886 ;
	setAttr ".cel[90].ep" 0.60973638296127319;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.6356697678565979;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.63937568664550781;
	setAttr ".cel[92].ec" -type "float3" 0.69260943 0.69260943 0.69260943 ;
	setAttr ".cel[93].ep" 0.64077138900756836;
	setAttr ".cel[93].ec" -type "float3" 0.9234792 0.9234792 0.9234792 ;
	setAttr ".cel[94].ep" 0.64240777492523193;
	setAttr ".cel[94].ec" -type "float3" 0.59102672 0.59102672 0.59102672 ;
	setAttr ".cel[95].ep" 0.64640247821807861;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.66747498512268066;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.67192578315734863;
	setAttr ".cel[97].ec" -type "float3" 0.71540314 0.71540314 0.71540314 ;
	setAttr ".cel[98].ep" 0.67360210418701172;
	setAttr ".cel[98].ec" -type "float3" 0.95387083 0.95387083 0.95387083 ;
	setAttr ".cel[99].ep" 0.6755673885345459;
	setAttr ".cel[99].ec" -type "float3" 0.61047733 0.61047733 0.61047733 ;
	setAttr ".cel[100].ep" 0.68036502599716187;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.7024114727973938;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.70557522773742676;
	setAttr ".cel[102].ec" -type "float3" 0.51231414 0.51231414 0.51231414 ;
	setAttr ".cel[103].ep" 0.70676678419113159;
	setAttr ".cel[103].ec" -type "float3" 0.68308556 0.68308556 0.68308556 ;
	setAttr ".cel[104].ep" 0.70816373825073242;
	setAttr ".cel[104].ec" -type "float3" 0.43717474 0.43717474 0.43717474 ;
	setAttr ".cel[105].ep" 0.7115740180015564;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.73068171739578247;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.73568236827850342;
	setAttr ".cel[107].ec" -type "float3" 0.57336307 0.57336307 0.57336307 ;
	setAttr ".cel[108].ep" 0.73756575584411621;
	setAttr ".cel[108].ec" -type "float3" 0.76448411 0.76448411 0.76448411 ;
	setAttr ".cel[109].ep" 0.73977380990982056;
	setAttr ".cel[109].ec" -type "float3" 0.48926982 0.48926982 0.48926982 ;
	setAttr ".cel[110].ep" 0.74516415596008301;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.7700456976890564;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.77472180128097534;
	setAttr ".cel[112].ec" -type "float3" 0.69446576 0.69446576 0.69446576 ;
	setAttr ".cel[113].ep" 0.77648293972015381;
	setAttr ".cel[113].ec" -type "float3" 0.92595434 0.92595434 0.92595434 ;
	setAttr ".cel[114].ep" 0.77854770421981812;
	setAttr ".cel[114].ec" -type "float3" 0.59261078 0.59261078 0.59261078 ;
	setAttr ".cel[115].ep" 0.78358811140060425;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.80301868915557861;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.80765217542648315;
	setAttr ".cel[117].ec" -type "float3" 0.65477717 0.65477717 0.65477717 ;
	setAttr ".cel[118].ep" 0.80939728021621704;
	setAttr ".cel[118].ec" -type "float3" 0.87303621 0.87303621 0.87303621 ;
	setAttr ".cel[119].ep" 0.81144320964813232;
	setAttr ".cel[119].ec" -type "float3" 0.55874318 0.55874318 0.55874318 ;
	setAttr ".cel[120].ep" 0.81643778085708618;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.83855599164962769;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.84207624197006226;
	setAttr ".cel[122].ec" -type "float3" 0.57457775 0.57457775 0.57457775 ;
	setAttr ".cel[123].ep" 0.84340208768844604;
	setAttr ".cel[123].ec" -type "float3" 0.76610368 0.76610368 0.76610368 ;
	setAttr ".cel[124].ep" 0.84495651721954346;
	setAttr ".cel[124].ec" -type "float3" 0.49030638 0.49030638 0.49030638 ;
	setAttr ".cel[125].ep" 0.84875112771987915;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.87082374095916748;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.87578988075256348;
	setAttr ".cel[127].ec" -type "float3" 0.58335739 0.58335739 0.58335739 ;
	setAttr ".cel[128].ep" 0.87766027450561523;
	setAttr ".cel[128].ec" -type "float3" 0.77780986 0.77780986 0.77780986 ;
	setAttr ".cel[129].ep" 0.87985306978225708;
	setAttr ".cel[129].ec" -type "float3" 0.49779829 0.49779829 0.49779829 ;
	setAttr ".cel[130].ep" 0.88520622253417969;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.90647256374359131;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.91039443016052246;
	setAttr ".cel[132].ec" -type "float3" 0.64513242 0.64513242 0.64513242 ;
	setAttr ".cel[133].ep" 0.91187143325805664;
	setAttr ".cel[133].ec" -type "float3" 0.8601765 0.8601765 0.8601765 ;
	setAttr ".cel[134].ep" 0.91360318660736084;
	setAttr ".cel[134].ec" -type "float3" 0.55051297 0.55051297 0.55051297 ;
	setAttr ".cel[135].ep" 0.91783058643341064;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.94539284706115723;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.9495043158531189;
	setAttr ".cel[137].ec" -type "float3" 0.68090898 0.68090898 0.68090898 ;
	setAttr ".cel[138].ep" 0.95105284452438354;
	setAttr ".cel[138].ec" -type "float3" 0.90787864 0.90787864 0.90787864 ;
	setAttr ".cel[139].ep" 0.95286828279495239;
	setAttr ".cel[139].ec" -type "float3" 0.58104235 0.58104235 0.58104235 ;
	setAttr ".cel[140].ep" 0.95730012655258179;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 0.97683930397033691;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[142].ep" 0.98114907741546631;
	setAttr ".cel[142].ec" -type "float3" 0.67916805 0.67916805 0.67916805 ;
	setAttr ".cel[143].ep" 0.98277229070663452;
	setAttr ".cel[143].ec" -type "float3" 0.90555739 0.90555739 0.90555739 ;
	setAttr ".cel[144].ep" 0.98467528820037842;
	setAttr ".cel[144].ec" -type "float3" 0.5795567 0.5795567 0.5795567 ;
	setAttr ".cel[145].ep" 0.98932087421417236;
	setAttr ".cel[145].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[146].ep" 1;
	setAttr ".cel[146].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialDigitBedCornerCut";
	rename -uid "C5D69C4F-2C41-BB47-2B08-E58E5BDD5A47";
createNode plusMinusAverage -n "MaterialDigitBedRising";
	rename -uid "BCAB6649-6C4E-3487-B5FF-59BC3A0DC674";
	setAttr -s 2 ".i1[1]"  -0.495;
createNode multDL -n "MaterialDigitBedRising0";
	rename -uid "93B6F5DA-234D-553B-2BDA-7BA87BEBBD21";
	setAttr ".i2" 1;
createNode multDL -n "MaterialDigitBedShoulder";
	rename -uid "3AAB3AF3-A746-68EF-2EC8-1788E4D8B508";
createNode plusMinusAverage -n "MaterialDigitBedShape";
	rename -uid "6D84AC0D-F840-B6FF-FF7D-EF93A5BF62A3";
	setAttr -s 5 ".i1[4]"  -0.064000003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDigitBedShape0";
	rename -uid "33756196-294F-92B4-8126-5AAD0C4E244B";
	setAttr ".i2" 23.1;
createNode multDL -n "MaterialDigitBedShape1";
	rename -uid "6759CA3B-B541-6905-6246-00AF00514BF4";
	setAttr ".i2" 4.43;
createNode multDL -n "MaterialDigitBedShape2";
	rename -uid "4C3854D2-ED4E-09A9-F68A-1B9DF2765BF6";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialDigitBedShape3";
	rename -uid "4DA1EA75-CB4D-BE5F-F1D6-6ABCD6D99025";
	setAttr ".i2" 0.031;
createNode plusMinusAverage -n "MaterialDigitBedPerimeterHalf";
	rename -uid "10929D06-2A44-B59F-B50D-24908D7D5BEA";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialDigitBedPerimeterHalf0";
	rename -uid "3FCFAAAB-9047-9B57-40F7-089A4D65171F";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialDigitBedPerimeterLimit";
	rename -uid "8585F09F-7843-F1BD-6A98-959DAD19892D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedPerimeter";
	rename -uid "AB2EEEAB-F645-F423-7723-EFA3B9010CB0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.49399998784065247;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.50599998235702515;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialDigitBedEndBedLimit";
	rename -uid "4FAEA82E-9A4C-99B9-736B-90BA4FEBFE58";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedEndBed";
	rename -uid "1E9547A0-B645-D49F-92BB-03935020293E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.74299997091293335;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.75499999523162842;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialDigitBedBedEnd";
	rename -uid "EE51A9D8-2041-9845-F113-D99CDCC50EB0";
createNode clamp -n "MaterialDigitBedOccupiedLimit";
	rename -uid "739712C6-6140-4573-EC32-4EB02B238595";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedOccupied";
	rename -uid "C17286D3-574C-1B9F-C5A2-1CA5E0B62212";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.93000000715255737;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialDigitBedPaleMoonX";
	rename -uid "9178BE4A-8D43-F9B3-192D-44B86143B03E";
	setAttr -s 3 ".i1[2]"  -1.090206027;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitBedPaleMoonX0";
	rename -uid "E552BA8D-D442-15E0-FDD7-1B9D0DDD4F54";
	setAttr ".i2" 2.4255543538316902;
createNode multDL -n "MaterialDigitBedPaleMoonX1";
	rename -uid "4631487B-6F4B-A461-1253-BE98A374AEDF";
	setAttr ".i2" 0.088941040549893879;
createNode plusMinusAverage -n "MaterialDigitBedPaleMoonY";
	rename -uid "AB5476B9-C448-2DB3-2BB2-80A4ACD2C4DE";
	setAttr -s 3 ".i1[2]"  -0.10905905;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitBedPaleMoonY0";
	rename -uid "B78A72B0-B741-C64B-1414-B980FD254156";
	setAttr ".i2" -0.16964679956739018;
createNode multDL -n "MaterialDigitBedPaleMoonY1";
	rename -uid "F9C2656F-2944-5826-DACB-63858BEC2C11";
	setAttr ".i2" 4.6265203415678533;
createNode multDL -n "MaterialDigitBedPaleMoonUU";
	rename -uid "545CACA0-1842-F029-19D1-669CC246146C";
createNode multDL -n "MaterialDigitBedPaleMoonVV";
	rename -uid "31FA4864-6948-C7B4-0EE7-A7BED0CEB718";
createNode plusMinusAverage -n "MaterialDigitBedPaleMoonRadius";
	rename -uid "DE3B3FBC-F54F-A6F1-914C-01911A951E79";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitBedPaleMoonRadius0";
	rename -uid "80F8A03C-4245-18F1-5070-88A480A94D2B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialDigitBedPaleMoonRadius1";
	rename -uid "D55FE69A-5348-EAC6-BA6D-80835D746C2E";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialDigitBedLunulaHalf";
	rename -uid "A29BE57E-F545-C9EE-D4D8-719B3024B12E";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialDigitBedLunulaHalf0";
	rename -uid "30CDFA6C-DE4A-DABF-8E74-2284A852A55D";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialDigitBedLunulaLimit";
	rename -uid "231BC249-8C4D-D2AE-CACD-84AE5205FF18";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedLunula";
	rename -uid "8BB694C1-9E4E-AB0C-7002-B9B00BE750C8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.55849999189376831;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialDigitBedJoinLimit";
	rename -uid "F8001D47-404B-0F75-3FB7-B197492A3570";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedJoin";
	rename -uid "038A1D7A-C54B-BDF0-7075-ACBB822EDBC0";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.68900001049041748;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.74900001287460327;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.79400002956390381;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode noise -n "MaterialDigitBedNarrowPink";
	rename -uid "995BC083-4241-CA06-DF50-E388CF45B50C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.88999998569488525;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDigitBedNarrowPinkMatrix";
	rename -uid "12BE104C-B74B-5675-03D1-26AB3A50C742";
	setAttr ".re" -type "float2" 26 5 ;
	setAttr ".of" -type "float2" 0.42140198 0.74572754 ;
createNode plusMinusAverage -n "MaterialDigitBedDermalRed";
	rename -uid "BB6736EE-5E4B-9A1A-A62C-FD9BD366067A";
	setAttr -s 6 ".i1[5]"  0.30199999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialDigitBedDermalRed0";
	rename -uid "3DDA5C4E-6F47-F604-483C-ED92D8C0A754";
	setAttr ".i2" -0.324;
createNode multDL -n "MaterialDigitBedDermalRed1";
	rename -uid "68C4735D-BA4D-26EE-F678-9CB29BA44E29";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialDigitBedDermalRed2";
	rename -uid "06997B42-B242-5497-DAF1-ED9D3C9589C9";
	setAttr ".i2" 0.388;
createNode multDL -n "MaterialDigitBedDermalRed3";
	rename -uid "20019888-124A-6031-8C1F-38B291A6147B";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialDigitBedDermalRed4";
	rename -uid "8442123A-9A40-EC0C-39C1-02BF27767D1E";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "MaterialDigitBedSoftBed";
	rename -uid "8E2AA0A7-4046-CC69-641D-1490E22935C8";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDigitBedSoftBed0";
	rename -uid "45264D65-8A43-D7B4-E6C3-7DBAC82A7308";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialDigitBedSoftBed1";
	rename -uid "690B2440-554D-D0A3-2AA3-549694372F89";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialDigitBedSoftBed2";
	rename -uid "E2F1250F-5340-3A15-8B92-2B8E5C38B371";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "MaterialDigitBedNap";
	rename -uid "43FC169D-384B-E473-431C-C79E4D8593FB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitBedNap0";
	rename -uid "316F179C-BE40-B8DC-3751-038C07D118A5";
	setAttr ".i2" 0.77;
createNode multDL -n "MaterialDigitBedNap1";
	rename -uid "E1092729-D646-6892-CBE9-308E12C0BBAA";
	setAttr ".i2" 0.23;
createNode clamp -n "MaterialDigitBedColourInputLimit";
	rename -uid "9A9C32FF-1D4B-9DAA-EC1A-B4A4F9F182EE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialDigitBedReliefInputLimit";
	rename -uid "E6641A6C-E441-C90C-CEFA-C8BA99E81AC1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialDigitBedFinishInputLimit";
	rename -uid "50358E3B-3947-CBFC-F782-F798BA41C366";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitBedBody";
	rename -uid "23F333BF-1144-6FCE-77E9-C1917EC1DE65";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.19461784 0.029556835 0.02842604 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.35640013 0.088655584 0.064803265 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.61049557 0.22322796 0.18116425 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.79910272 0.43415365 0.35640013 ;
createNode ramp -n "MaterialDigitBedFinish";
	rename -uid "A22A4626-A743-D2E8-5F97-90B272F26854";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode ramp -n "MaterialDigitBedFieldSection";
	rename -uid "343F701B-2F4B-24C3-FE98-E5B3EF789536";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialDigitBed";
	rename -uid "B544A489-2D4D-2BD4-5B7F-A0B26B30E6CA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.741 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.95 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.018 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 7.55 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 0.681 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.086 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3990000486373901;
	setAttr ".specular_anisotropy" 0.14499999582767487;
	setAttr ".subsurface" 0.42199999094009399;
	setAttr ".subsurface_scale" 0.083;
	setAttr ".coat" 0.027000000700354576;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"NailUnit\", \"cm\": [1.741, 1.95, 0.018], \"componentUuid\": \"1c03af58-c2ab-59b8-bb4d-ce42bed89d69\", \"composition\": \"Nail bed and translucent plate viewed from above\", \"coverageMode\": \"cutout\", \"depthCm\": 0.018, \"digest\": \"23e561514f37c45324dacdb38314a3398ad41a5b041912570e3649866a499e5e\", \"domain\": \"surfaceHeight\", \"evidence\": \"The nail sits on a longitudinally ridged bed. The distal portion of the matrix shows through the plate. The nail bed and hard translucent plate share a local frame. The opaque support ends before the plate. Transfer properties and thicknesses are authored. The rest-space preview is not a combined lit rendering.\", \"family\": \"Nail unit\", \"fineMm\": 0.086, \"finish\": \"Pigment ends at the attached margin\", \"heightCm\": 1.95, \"high\": 0.58, \"ior\": 1.399, \"key\": \"DigitBed\", \"largeMm\": 7.55, \"layerUuid\": \"91399712-5a49-5821-beda-3537fef14d23\", \"liquid\": false, \"low\": 0.27, \"midMm\": 0.681, \"name\": \"thumbnail, soft nail bed\", \"objectUuid\": \"3e9682c2-7bc9-53e2-8561-9f4fdfce4815\", \"offset\": 0.448, \"opacity\": 1.0, \"orientation\": \"+U across the nail. +V runs towards the free edge. +N faces out from the bed.\", \"placement\": \"Distal thumbnail\", \"placementRules\": {\"opposite\": null, \"phase\": \"resting\", \"pores\": \"unresolved\", \"position\": [0.448, 0.04, 0.412, 0.216], \"profile\": {\"bearing\": 2.1, \"count\": 29, \"tip\": 0.749, \"warp\": 0.094}, \"seat\": \"3478798b-69f7-551d-afbc-2bc00cde22d7\", \"side\": 1, \"support\": null}, \"process\": \"study_skin_bed\", \"runs\": 29, \"settings\": {\"anisotropy\": 0.145, \"coat\": 0.027, \"subsurface\": 0.422, \"subsurfaceMm\": 0.83}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/5-1-layers-of-the-skin\", \"https://dermnetnz.org/cme/principles/examination-of-the-nails\", \"https://www.ncbi.nlm.nih.gov/sites/books/NBK534769/?report=printable\", \"https://dermnetnz.org/cme/principles/structure-of-the-epidermis\"], \"structure\": \"Pale proximal lunula crossing the longitudinal ridges\", \"tones\": [\"7a302f\", \"a15448\", \"cd8276\", \"e7b0a1\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"3844af88-2e6b-562e-88c5-eaef3fb0cc96\", \"warpFraction\": 0.094, \"widthCm\": 1.741}");
createNode bump2d -n "MaterialDigitBedImpression";
	rename -uid "3A455376-4945-38F5-0002-9D89A22E613C";
	setAttr ".bd" 0.017999999225139618;
createNode shadingEngine -n "MaterialDigitBedCasting";
	rename -uid "7F5DBFAB-EE46-2DFD-F344-FC81BABE4835";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "821736E1-CC43-6A02-799D-95A488A71B11";
createNode polyCube -n "polyCube1";
	rename -uid "9BB6A156-EE4D-216B-D7A1-059D3E668B68";
	setAttr ".w" 1.741;
	setAttr ".h" 0.38302;
	setAttr ".d" 1.95;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel1";
	rename -uid "AE1FF005-9A44-E594-5F73-03935842D363";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialDigitBedRead";
	rename -uid "546C4001-8645-4F30-BDE9-9C8CE8999439";
createNode ramp -n "MaterialDigitPlateBreadth";
	rename -uid "57E98A67-9144-E976-A316-B78625DE5927";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialDigitPlateBreadthFrame";
	rename -uid "40126DC2-2941-54A1-713A-5C98BAA119C8";
createNode ramp -n "MaterialDigitPlateLength";
	rename -uid "64AF4922-3641-53E2-5C36-96AA1E27CDC6";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialDigitPlateLengthFrame";
	rename -uid "1B59AB01-254C-9DB8-ECA9-96AFC02E4303";
createNode noise -n "MaterialDigitPlateVascular";
	rename -uid "794E9707-C445-CDA4-BBB5-8598AF7379DF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDigitPlateVascularMatrix";
	rename -uid "0900C404-8847-1FF7-8429-5D8FCDC4FE49";
	setAttr ".of" -type "float2" 0.30032349 0.9536438 ;
	setAttr ".r" 2.1;
createNode noise -n "MaterialDigitPlateBasalMelanin";
	rename -uid "AE3C3158-B448-50AB-AFCA-969FE442B568";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.86000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDigitPlateBasalMelaninMatrix";
	rename -uid "F594ADFC-3B4F-50E0-CDE2-2C9D18AD5AD0";
	setAttr ".re" -type "float2" 19 16 ;
	setAttr ".of" -type "float2" 0.2071991 0.53761292 ;
createNode noise -n "MaterialDigitPlateDriftTension";
	rename -uid "01B43C17-2E49-7F62-DE8A-259A7F4F4EF4";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDigitPlateDriftTensionMatrix";
	rename -uid "AD5AEC28-B54F-50E4-2178-C3BA23E68C7B";
	setAttr ".of" -type "float2" 0.75093079 0.54577637 ;
	setAttr ".r" 2.1;
createNode noise -n "MaterialDigitPlateCorneum";
	rename -uid "1125F288-2941-5092-16FC-E3A172729884";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialDigitPlateCorneumMatrix";
	rename -uid "AAF8604B-064F-40FA-5E93-418499B79938";
	setAttr ".re" -type "float2" 101 92 ;
	setAttr ".of" -type "float2" 0.65022278 0.71833801 ;
createNode noise -n "MaterialDigitPlateLay";
	rename -uid "0991577F-FC4D-2DB8-8481-2189CB228C5D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialDigitPlateLayMatrix";
	rename -uid "05BE153D-AE4C-8277-8100-DC8FBD74861C";
	setAttr ".re" -type "float2" 111 56 ;
	setAttr ".of" -type "float2" 0.9030304 0.51197815 ;
	setAttr ".r" 16.1;
createNode plusMinusAverage -n "MaterialDigitPlateArch";
	rename -uid "8EBBD04F-294D-837A-0EDE-06B875A5F91C";
	setAttr -s 2 ".i1[1]"  -0.5;
createNode multDL -n "MaterialDigitPlateArch0";
	rename -uid "A79EBB42-7048-950D-AB3F-1687465E0A72";
	setAttr ".i2" 1;
createNode multDL -n "MaterialDigitPlateArchCurve";
	rename -uid "A5A0D6E9-674B-B168-A8BC-8F8B28B37CC7";
createNode plusMinusAverage -n "MaterialDigitPlateDistal";
	rename -uid "77B1144C-6C43-04C2-0814-0D9C68C737BE";
	setAttr -s 4 ".i1[3]"  0;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDigitPlateDistal0";
	rename -uid "3CC97B3B-EC40-431D-BF5D-A7A7FD26F45B";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialDigitPlateDistal1";
	rename -uid "8B111077-6744-2E10-9BDB-9CA07E7E5254";
	setAttr ".i2" 0.512;
createNode multDL -n "MaterialDigitPlateDistal2";
	rename -uid "885BFCD6-0943-8374-B608-C192A1A6A67E";
	setAttr ".i2" 0.066;
createNode plusMinusAverage -n "MaterialDigitPlatePlateGrowth";
	rename -uid "FF672C10-854A-BE9E-F6D9-C89AF25B2D1A";
	setAttr -s 4 ".i1[3]"  0.026000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialDigitPlatePlateGrowth0";
	rename -uid "FE71C854-1F45-160E-A8B7-E489B7DD58A6";
	setAttr ".i2" 0.926;
createNode multDL -n "MaterialDigitPlatePlateGrowth1";
	rename -uid "A136742E-E945-D03A-8BB3-82B3C90FC194";
	setAttr ".i2" 0.043;
createNode multDL -n "MaterialDigitPlatePlateGrowth2";
	rename -uid "2FB3A4A7-F842-5169-0EAC-4584B8B7F98D";
	setAttr ".i2" 0.009;
createNode clamp -n "MaterialDigitPlateLongFlutesLimit";
	rename -uid "F677F5D7-FD4B-0F2C-7C67-3395F0085F8F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlateLongFlutes";
	rename -uid "F2118C9E-6848-FF7A-48E2-5999A67D4CE1";
	setAttr ".in" 2;
	setAttr -s 147 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.016134530305862427;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.019956614822149277;
	setAttr ".cel[2].ec" -type "float3" 0.59327608 0.59327608 0.59327608 ;
	setAttr ".cel[3].ep" 0.021396100521087646;
	setAttr ".cel[3].ec" -type "float3" 0.79103476 0.79103476 0.79103476 ;
	setAttr ".cel[4].ep" 0.023083774372935295;
	setAttr ".cel[4].ec" -type "float3" 0.50626224 0.50626224 0.50626224 ;
	setAttr ".cel[5].ep" 0.02720368281006813;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.045711047947406769;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.049108479171991348;
	setAttr ".cel[7].ec" -type "float3" 0.56874251 0.56874251 0.56874251 ;
	setAttr ".cel[8].ep" 0.050388030707836151;
	setAttr ".cel[8].ec" -type "float3" 0.75832337 0.75832337 0.75832337 ;
	setAttr ".cel[9].ep" 0.051888193935155869;
	setAttr ".cel[9].ec" -type "float3" 0.48532695 0.48532695 0.48532695 ;
	setAttr ".cel[10].ep" 0.055550359189510345;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.079002171754837036;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.083522260189056396;
	setAttr ".cel[12].ec" -type "float3" 0.59535021 0.59535021 0.59535021 ;
	setAttr ".cel[13].ep" 0.085224635899066925;
	setAttr ".cel[13].ec" -type "float3" 0.79380029 0.79380029 0.79380029 ;
	setAttr ".cel[14].ep" 0.087220519781112671;
	setAttr ".cel[14].ec" -type "float3" 0.5080322 0.5080322 0.5080322 ;
	setAttr ".cel[15].ep" 0.092092826962471008;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.11819111555814743;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.12239905446767807;
	setAttr ".cel[17].ec" -type "float3" 0.69027096 0.69027096 0.69027096 ;
	setAttr ".cel[18].ep" 0.12398386001586914;
	setAttr ".cel[18].ec" -type "float3" 0.92036122 0.92036122 0.92036122 ;
	setAttr ".cel[19].ep" 0.12584191560745239;
	setAttr ".cel[19].ec" -type "float3" 0.58903122 0.58903122 0.58903122 ;
	setAttr ".cel[20].ep" 0.13037773966789246;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.14928217232227325;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.15375876426696777;
	setAttr ".cel[22].ec" -type "float3" 0.70435351 0.70435351 0.70435351 ;
	setAttr ".cel[23].ep" 0.15544474124908447;
	setAttr ".cel[23].ec" -type "float3" 0.93913805 0.93913805 0.93913805 ;
	setAttr ".cel[24].ep" 0.15742142498493195;
	setAttr ".cel[24].ec" -type "float3" 0.60104835 0.60104835 0.60104835 ;
	setAttr ".cel[25].ep" 0.16224682331085205;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.18434420228004456;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.18903960287570953;
	setAttr ".cel[27].ec" -type "float3" 0.61018729 0.61018729 0.61018729 ;
	setAttr ".cel[28].ep" 0.1908079981803894;
	setAttr ".cel[28].ec" -type "float3" 0.81358308 0.81358308 0.81358308 ;
	setAttr ".cel[29].ep" 0.19288130104541779;
	setAttr ".cel[29].ec" -type "float3" 0.52069318 0.52069318 0.52069318 ;
	setAttr ".cel[30].ep" 0.19794256985187531;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.21900488436222076;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.22308571636676788;
	setAttr ".cel[32].ec" -type "float3" 0.53621179 0.53621179 0.53621179 ;
	setAttr ".cel[33].ep" 0.22462265193462372;
	setAttr ".cel[33].ec" -type "float3" 0.71494907 0.71494907 0.71494907 ;
	setAttr ".cel[34].ep" 0.22642457485198975;
	setAttr ".cel[34].ec" -type "float3" 0.45756739 0.45756739 0.45756739 ;
	setAttr ".cel[35].ep" 0.23082339763641357;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.25211486220359802;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.25620570778846741;
	setAttr ".cel[37].ec" -type "float3" 0.63159245 0.63159245 0.63159245 ;
	setAttr ".cel[38].ep" 0.25774642825126648;
	setAttr ".cel[38].ec" -type "float3" 0.84212333 0.84212333 0.84212333 ;
	setAttr ".cel[39].ep" 0.25955274701118469;
	setAttr ".cel[39].ec" -type "float3" 0.53895891 0.53895891 0.53895891 ;
	setAttr ".cel[40].ep" 0.26396235823631287;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.28823399543762207;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.2931438684463501;
	setAttr ".cel[42].ec" -type "float3" 0.71406239 0.71406239 0.71406239 ;
	setAttr ".cel[43].ep" 0.29499304294586182;
	setAttr ".cel[43].ec" -type "float3" 0.95208317 0.95208317 0.95208317 ;
	setAttr ".cel[44].ep" 0.29716101288795471;
	setAttr ".cel[44].ec" -type "float3" 0.60933328 0.60933328 0.60933328 ;
	setAttr ".cel[45].ep" 0.30245348811149597;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.32826998829841614;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.33137950301170349;
	setAttr ".cel[47].ec" -type "float3" 0.63639164 0.63639164 0.63639164 ;
	setAttr ".cel[48].ep" 0.33255061507225037;
	setAttr ".cel[48].ec" -type "float3" 0.84852219 0.84852219 0.84852219 ;
	setAttr ".cel[49].ep" 0.33392363786697388;
	setAttr ".cel[49].ec" -type "float3" 0.54305422 0.54305422 0.54305422 ;
	setAttr ".cel[50].ep" 0.33727547526359558;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.35519522428512573;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.36018836498260498;
	setAttr ".cel[52].ec" -type "float3" 0.72062057 0.72062057 0.72062057 ;
	setAttr ".cel[53].ep" 0.36206889152526855;
	setAttr ".cel[53].ec" -type "float3" 0.96082741 0.96082741 0.96082741 ;
	setAttr ".cel[54].ep" 0.36427363753318787;
	setAttr ".cel[54].ec" -type "float3" 0.61492956 0.61492956 0.61492956 ;
	setAttr ".cel[55].ep" 0.36965584754943848;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.38982954621315002;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.39423865079879761;
	setAttr ".cel[57].ec" -type "float3" 0.72300071 0.72300071 0.72300071 ;
	setAttr ".cel[58].ep" 0.3958992063999176;
	setAttr ".cel[58].ec" -type "float3" 0.96400094 0.96400094 0.96400094 ;
	setAttr ".cel[59].ep" 0.39784610271453857;
	setAttr ".cel[59].ec" -type "float3" 0.61696059 0.61696059 0.61696059 ;
	setAttr ".cel[60].ep" 0.40259876847267151;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.42548099160194397;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.42887508869171143;
	setAttr ".cel[62].ec" -type "float3" 0.69150114 0.69150114 0.69150114 ;
	setAttr ".cel[63].ep" 0.43015336990356445;
	setAttr ".cel[63].ec" -type "float3" 0.92200148 0.92200148 0.92200148 ;
	setAttr ".cel[64].ep" 0.43165206909179688;
	setAttr ".cel[64].ec" -type "float3" 0.59008098 0.59008098 0.59008098 ;
	setAttr ".cel[65].ep" 0.43531063199043274;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.4623456597328186;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.46609047055244446;
	setAttr ".cel[67].ec" -type "float3" 0.53980267 0.53980267 0.53980267 ;
	setAttr ".cel[68].ep" 0.46750083565711975;
	setAttr ".cel[68].ec" -type "float3" 0.71973687 0.71973687 0.71973687 ;
	setAttr ".cel[69].ep" 0.46915438771247864;
	setAttr ".cel[69].ec" -type "float3" 0.46063158 0.46063158 0.46063158 ;
	setAttr ".cel[70].ep" 0.47319099307060242;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.49440473318099976;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.49824315309524536;
	setAttr ".cel[72].ec" -type "float3" 0.58145994 0.58145994 0.58145994 ;
	setAttr ".cel[73].ep" 0.49968880414962769;
	setAttr ".cel[73].ec" -type "float3" 0.77527994 0.77527994 0.77527994 ;
	setAttr ".cel[74].ep" 0.50138366222381592;
	setAttr ".cel[74].ec" -type "float3" 0.49617916 0.49617916 0.49617916 ;
	setAttr ".cel[75].ep" 0.50552117824554443;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.52899426221847534;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.53376895189285278;
	setAttr ".cel[77].ec" -type "float3" 0.65586138 0.65586138 0.65586138 ;
	setAttr ".cel[78].ep" 0.53556722402572632;
	setAttr ".cel[78].ec" -type "float3" 0.87448186 0.87448186 0.87448186 ;
	setAttr ".cel[79].ep" 0.53767549991607666;
	setAttr ".cel[79].ec" -type "float3" 0.55966836 0.55966836 0.55966836 ;
	setAttr ".cel[80].ep" 0.54282224178314209;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.56172233819961548;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.56467545032501221;
	setAttr ".cel[82].ec" -type "float3" 0.58962035 0.58962035 0.58962035 ;
	setAttr ".cel[83].ep" 0.565787672996521;
	setAttr ".cel[83].ec" -type "float3" 0.78616053 0.78616053 0.78616053 ;
	setAttr ".cel[84].ep" 0.56709170341491699;
	setAttr ".cel[84].ec" -type "float3" 0.50314271 0.50314271 0.50314271 ;
	setAttr ".cel[85].ep" 0.5702749490737915;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.60069096088409424;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.60381424427032471;
	setAttr ".cel[87].ec" -type "float3" 0.51068974 0.51068974 0.51068974 ;
	setAttr ".cel[88].ep" 0.60499054193496704;
	setAttr ".cel[88].ec" -type "float3" 0.68091965 0.68091965 0.68091965 ;
	setAttr ".cel[89].ep" 0.60636967420578003;
	setAttr ".cel[89].ec" -type "float3" 0.4357886 0.4357886 0.4357886 ;
	setAttr ".cel[90].ep" 0.60973638296127319;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.6356697678565979;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.63937568664550781;
	setAttr ".cel[92].ec" -type "float3" 0.69260943 0.69260943 0.69260943 ;
	setAttr ".cel[93].ep" 0.64077138900756836;
	setAttr ".cel[93].ec" -type "float3" 0.9234792 0.9234792 0.9234792 ;
	setAttr ".cel[94].ep" 0.64240777492523193;
	setAttr ".cel[94].ec" -type "float3" 0.59102672 0.59102672 0.59102672 ;
	setAttr ".cel[95].ep" 0.64640247821807861;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.66747498512268066;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.67192578315734863;
	setAttr ".cel[97].ec" -type "float3" 0.71540314 0.71540314 0.71540314 ;
	setAttr ".cel[98].ep" 0.67360210418701172;
	setAttr ".cel[98].ec" -type "float3" 0.95387083 0.95387083 0.95387083 ;
	setAttr ".cel[99].ep" 0.6755673885345459;
	setAttr ".cel[99].ec" -type "float3" 0.61047733 0.61047733 0.61047733 ;
	setAttr ".cel[100].ep" 0.68036502599716187;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.7024114727973938;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.70557522773742676;
	setAttr ".cel[102].ec" -type "float3" 0.51231414 0.51231414 0.51231414 ;
	setAttr ".cel[103].ep" 0.70676678419113159;
	setAttr ".cel[103].ec" -type "float3" 0.68308556 0.68308556 0.68308556 ;
	setAttr ".cel[104].ep" 0.70816373825073242;
	setAttr ".cel[104].ec" -type "float3" 0.43717474 0.43717474 0.43717474 ;
	setAttr ".cel[105].ep" 0.7115740180015564;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.73068171739578247;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.73568236827850342;
	setAttr ".cel[107].ec" -type "float3" 0.57336307 0.57336307 0.57336307 ;
	setAttr ".cel[108].ep" 0.73756575584411621;
	setAttr ".cel[108].ec" -type "float3" 0.76448411 0.76448411 0.76448411 ;
	setAttr ".cel[109].ep" 0.73977380990982056;
	setAttr ".cel[109].ec" -type "float3" 0.48926982 0.48926982 0.48926982 ;
	setAttr ".cel[110].ep" 0.74516415596008301;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.7700456976890564;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.77472180128097534;
	setAttr ".cel[112].ec" -type "float3" 0.69446576 0.69446576 0.69446576 ;
	setAttr ".cel[113].ep" 0.77648293972015381;
	setAttr ".cel[113].ec" -type "float3" 0.92595434 0.92595434 0.92595434 ;
	setAttr ".cel[114].ep" 0.77854770421981812;
	setAttr ".cel[114].ec" -type "float3" 0.59261078 0.59261078 0.59261078 ;
	setAttr ".cel[115].ep" 0.78358811140060425;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.80301868915557861;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.80765217542648315;
	setAttr ".cel[117].ec" -type "float3" 0.65477717 0.65477717 0.65477717 ;
	setAttr ".cel[118].ep" 0.80939728021621704;
	setAttr ".cel[118].ec" -type "float3" 0.87303621 0.87303621 0.87303621 ;
	setAttr ".cel[119].ep" 0.81144320964813232;
	setAttr ".cel[119].ec" -type "float3" 0.55874318 0.55874318 0.55874318 ;
	setAttr ".cel[120].ep" 0.81643778085708618;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.83855599164962769;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.84207624197006226;
	setAttr ".cel[122].ec" -type "float3" 0.57457775 0.57457775 0.57457775 ;
	setAttr ".cel[123].ep" 0.84340208768844604;
	setAttr ".cel[123].ec" -type "float3" 0.76610368 0.76610368 0.76610368 ;
	setAttr ".cel[124].ep" 0.84495651721954346;
	setAttr ".cel[124].ec" -type "float3" 0.49030638 0.49030638 0.49030638 ;
	setAttr ".cel[125].ep" 0.84875112771987915;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.87082374095916748;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.87578988075256348;
	setAttr ".cel[127].ec" -type "float3" 0.58335739 0.58335739 0.58335739 ;
	setAttr ".cel[128].ep" 0.87766027450561523;
	setAttr ".cel[128].ec" -type "float3" 0.77780986 0.77780986 0.77780986 ;
	setAttr ".cel[129].ep" 0.87985306978225708;
	setAttr ".cel[129].ec" -type "float3" 0.49779829 0.49779829 0.49779829 ;
	setAttr ".cel[130].ep" 0.88520622253417969;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.90647256374359131;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.91039443016052246;
	setAttr ".cel[132].ec" -type "float3" 0.64513242 0.64513242 0.64513242 ;
	setAttr ".cel[133].ep" 0.91187143325805664;
	setAttr ".cel[133].ec" -type "float3" 0.8601765 0.8601765 0.8601765 ;
	setAttr ".cel[134].ep" 0.91360318660736084;
	setAttr ".cel[134].ec" -type "float3" 0.55051297 0.55051297 0.55051297 ;
	setAttr ".cel[135].ep" 0.91783058643341064;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.94539284706115723;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.9495043158531189;
	setAttr ".cel[137].ec" -type "float3" 0.68090898 0.68090898 0.68090898 ;
	setAttr ".cel[138].ep" 0.95105284452438354;
	setAttr ".cel[138].ec" -type "float3" 0.90787864 0.90787864 0.90787864 ;
	setAttr ".cel[139].ep" 0.95286828279495239;
	setAttr ".cel[139].ec" -type "float3" 0.58104235 0.58104235 0.58104235 ;
	setAttr ".cel[140].ep" 0.95730012655258179;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 0.97683930397033691;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[142].ep" 0.98114907741546631;
	setAttr ".cel[142].ec" -type "float3" 0.67916805 0.67916805 0.67916805 ;
	setAttr ".cel[143].ep" 0.98277229070663452;
	setAttr ".cel[143].ec" -type "float3" 0.90555739 0.90555739 0.90555739 ;
	setAttr ".cel[144].ep" 0.98467528820037842;
	setAttr ".cel[144].ec" -type "float3" 0.5795567 0.5795567 0.5795567 ;
	setAttr ".cel[145].ep" 0.98932087421417236;
	setAttr ".cel[145].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[146].ep" 1;
	setAttr ".cel[146].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialDigitPlateCornerCut";
	rename -uid "9F58AF25-3949-26FE-DCA3-72AB0A2EB1B2";
createNode plusMinusAverage -n "MaterialDigitPlateRising";
	rename -uid "AE87B225-9C4F-B9D9-7417-259DE4D382EE";
	setAttr -s 2 ".i1[1]"  -0.495;
createNode multDL -n "MaterialDigitPlateRising0";
	rename -uid "816B2EF5-EC40-98FB-738A-C8B7C4679682";
	setAttr ".i2" 1;
createNode multDL -n "MaterialDigitPlateShoulder";
	rename -uid "8E48F419-1145-AA2F-229E-42A5A5331C03";
createNode plusMinusAverage -n "MaterialDigitPlateShape";
	rename -uid "29E14518-C640-B463-B82A-6FB0D8B378A4";
	setAttr -s 5 ".i1[4]"  -0.064000003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDigitPlateShape0";
	rename -uid "E62FC496-504D-3ECF-A10F-D7BB93995F4A";
	setAttr ".i2" 23.1;
createNode multDL -n "MaterialDigitPlateShape1";
	rename -uid "D989FDFF-2E4E-9418-40D0-058444562240";
	setAttr ".i2" 4.43;
createNode multDL -n "MaterialDigitPlateShape2";
	rename -uid "3A092D3D-5A41-684E-07B8-C3AE9721ED88";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialDigitPlateShape3";
	rename -uid "14146ADF-5C41-961D-F402-7988EE95FD90";
	setAttr ".i2" 0.031;
createNode plusMinusAverage -n "MaterialDigitPlatePerimeterHalf";
	rename -uid "F10C3BB3-4F44-6A93-B3AF-BA8ED37F4234";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialDigitPlatePerimeterHalf0";
	rename -uid "0671FB3F-9B40-6ECF-5378-17845B47E9B7";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialDigitPlatePerimeterLimit";
	rename -uid "67F68E2C-1848-B2CC-EF1B-B1915DC85738";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlatePerimeter";
	rename -uid "84A3E76F-7146-30D9-C601-DEBEEABB8873";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.49399998784065247;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.50599998235702515;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialDigitPlateEndBedLimit";
	rename -uid "7DA9D84A-6E4D-437A-758C-65A43A1B7151";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlateEndBed";
	rename -uid "473ED29A-9F4C-3557-6A84-FB9BB1245A62";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.74299997091293335;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.75499999523162842;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialDigitPlateOccupiedLimit";
	rename -uid "2DC650CD-AC4C-E88A-3FB3-1E8955AFBF41";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlateOccupied";
	rename -uid "7DF5C982-0A4D-0B33-6BD0-67B21D3F7F59";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.93000000715255737;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialDigitPlatePaleMoonX";
	rename -uid "7DAC40BE-F046-DF5D-C2FB-A89FCC321DA3";
	setAttr -s 3 ".i1[2]"  -1.090206027;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitPlatePaleMoonX0";
	rename -uid "88D44CAC-8341-CA74-B65E-B98B36B6F08E";
	setAttr ".i2" 2.4255543538316902;
createNode multDL -n "MaterialDigitPlatePaleMoonX1";
	rename -uid "232B69EB-464A-93B4-3906-158191E9B57C";
	setAttr ".i2" 0.088941040549893879;
createNode plusMinusAverage -n "MaterialDigitPlatePaleMoonY";
	rename -uid "4C07DA75-124B-F14A-AE09-208855609EC5";
	setAttr -s 3 ".i1[2]"  -0.10905905;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitPlatePaleMoonY0";
	rename -uid "7FF7DB0B-E745-9256-CBA7-C3BA66D8214C";
	setAttr ".i2" -0.16964679956739018;
createNode multDL -n "MaterialDigitPlatePaleMoonY1";
	rename -uid "C7B86F43-D944-D412-D315-3B998C2BD67D";
	setAttr ".i2" 4.6265203415678533;
createNode multDL -n "MaterialDigitPlatePaleMoonUU";
	rename -uid "3AE785F2-014B-FD32-33F2-3FAFE327C271";
createNode multDL -n "MaterialDigitPlatePaleMoonVV";
	rename -uid "27C1926B-C841-A8A4-CB1C-13BDDBCCDD74";
createNode plusMinusAverage -n "MaterialDigitPlatePaleMoonRadius";
	rename -uid "FE72B669-5F4E-2BFC-B34D-5A8B43630AA2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialDigitPlatePaleMoonRadius0";
	rename -uid "6EBEF460-AC49-4DE5-CD9A-C5AE00ED28A1";
	setAttr ".i2" 1;
createNode multDL -n "MaterialDigitPlatePaleMoonRadius1";
	rename -uid "10A5B965-9943-6DC3-02CD-A1B508B28E42";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialDigitPlateLunulaHalf";
	rename -uid "8F04C0E1-3D40-C5C1-2051-AEAF97CC4A0C";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialDigitPlateLunulaHalf0";
	rename -uid "A8ADC191-5340-77EF-F2D4-1EB1FC7F2D49";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialDigitPlateLunulaLimit";
	rename -uid "F7DF4251-7842-35E5-49C9-D89367A77877";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlateLunula";
	rename -uid "CE864976-5844-5CF4-D63C-F9A4CBAE00F9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.55849999189376831;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialDigitPlateJoinLimit";
	rename -uid "94819C97-C94D-FD3B-DEE9-5CA82B8C0DFF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlateJoin";
	rename -uid "6551B555-BA4F-263A-759A-52AE5896CE5D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.68900001049041748;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.74900001287460327;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.79400002956390381;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialDigitPlateClipped";
	rename -uid "EF7DFEFA-2949-4530-E948-55B69F026095";
createNode plusMinusAverage -n "MaterialDigitPlateMilk";
	rename -uid "7E110775-6D43-281B-E38E-99A23C3F7726";
	setAttr -s 5 ".i1[4]"  0.27000001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDigitPlateMilk0";
	rename -uid "DC17E7B4-0B44-8985-9CA3-1E9C2B4E716E";
	setAttr ".i2" 0.181;
createNode multDL -n "MaterialDigitPlateMilk1";
	rename -uid "FC9059EC-9B43-FFA1-8CDC-65BE4AC6109B";
	setAttr ".i2" 0.31;
createNode multDL -n "MaterialDigitPlateMilk2";
	rename -uid "AE06E434-0047-15A1-632C-23A1E66810A1";
	setAttr ".i2" 0.193;
createNode multDL -n "MaterialDigitPlateMilk3";
	rename -uid "A05FB877-DB41-DD7D-9495-06B3A96FC25F";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "MaterialDigitPlateArc";
	rename -uid "9A9C625D-394F-40B5-9987-999B27F7A0DD";
	setAttr -s 5 ".i1[4]"  0.50999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDigitPlateArc0";
	rename -uid "53CD151E-454B-5235-8C4A-539183227822";
	setAttr ".i2" -1.62;
createNode multDL -n "MaterialDigitPlateArc1";
	rename -uid "74C309B4-6549-4DE1-09F6-3694D293B39E";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialDigitPlateArc2";
	rename -uid "E75B7B96-B444-CCCF-AA0F-9CA57F97C7C6";
	setAttr ".i2" 0.174;
createNode multDL -n "MaterialDigitPlateArc3";
	rename -uid "6A3B64C7-514C-0EF1-EBBB-C99AD782EEFD";
	setAttr ".i2" -0.34;
createNode plusMinusAverage -n "MaterialDigitPlatePolished";
	rename -uid "F6A8462D-5A47-A2BA-D96C-99B2A531F7AF";
	setAttr -s 5 ".i1[4]"  0.63200003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialDigitPlatePolished0";
	rename -uid "72B6E6FE-934D-2B2D-D48E-219188B95091";
	setAttr ".i2" -0.318;
createNode multDL -n "MaterialDigitPlatePolished1";
	rename -uid "DDAD28DD-794C-75B1-9717-7BA5CF22F101";
	setAttr ".i2" -0.346;
createNode multDL -n "MaterialDigitPlatePolished2";
	rename -uid "13B2BFEC-5647-DC8C-DF51-A7A63D1D5DD7";
	setAttr ".i2" 0.198;
createNode multDL -n "MaterialDigitPlatePolished3";
	rename -uid "213CFE60-9047-586C-3F12-43A303809551";
	setAttr ".i2" 0.104;
createNode clamp -n "MaterialDigitPlateColourInputLimit";
	rename -uid "B8AB862D-F84D-062A-26FD-38AC30796A17";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialDigitPlateReliefInputLimit";
	rename -uid "F55E1A63-1646-2E85-DE1B-1D9086E0A9F4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialDigitPlateFinishInputLimit";
	rename -uid "4A641211-C847-ECBA-D41C-058BC04B996A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialDigitPlateBody";
	rename -uid "664FD23F-DD40-D967-4C1B-0B828186433F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.50288647 0.25015828 0.16513219 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.60382736 0.36130679 0.23074006 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79910272 0.61049557 0.40197778 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.91309863 0.8307699 0.69387174 ;
createNode ramp -n "MaterialDigitPlateFinish";
	rename -uid "88286387-A842-D2D5-0F3E-E3BC13B322B5";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.551 0.551 0.551 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.37450001 0.37450001 0.37450001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.198 0.198 0.198 ;
createNode ramp -n "MaterialDigitPlateFieldSection";
	rename -uid "F91386E2-D54E-D5B4-DF5B-2D86A8FB5E7E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialDigitPlate";
	rename -uid "F41F13DB-4849-8223-83B5-B1BC8A0E8910";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 1.741 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.95 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0196 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 7.55 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 0.681 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.086 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.37000000476837158;
	setAttr ".transmission" 0.6679999828338623;
	setAttr ".transmission_depth" 0.056999999999999995;
	setAttr ".subsurface" 0.13300000131130219;
	setAttr ".subsurface_scale" 0.031;
	setAttr ".coat" 0.050999999046325684;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"NailUnit\", \"cm\": [1.741, 1.95, 0.0196], \"componentUuid\": \"1c03af58-c2ab-59b8-bb4d-ce42bed89d69\", \"composition\": \"Nail bed and translucent plate viewed from above\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0196, \"digest\": \"430e37c96f552c411fa9a2c420aa4663ae0b6f930bc4b0a1385689d522649884\", \"domain\": \"surfaceHeight\", \"evidence\": \"The nail sits on a longitudinally ridged bed. The distal portion of the matrix shows through the plate. The nail bed and hard translucent plate share a local frame. The opaque support ends before the plate. Transfer properties and thicknesses are authored. The rest-space preview is not a combined lit rendering.\", \"family\": \"Nail unit\", \"fineMm\": 0.086, \"finish\": \"Translucent horn with a lightly worn lip\", \"heightCm\": 1.95, \"high\": 0.551, \"ior\": 1.518, \"key\": \"DigitPlate\", \"largeMm\": 7.55, \"layerUuid\": \"015b696c-6d15-5ee4-abd1-3080c9bad8dd\", \"liquid\": false, \"low\": 0.198, \"midMm\": 0.681, \"name\": \"thumbnail, keratin plate\", \"objectUuid\": \"3e9682c2-7bc9-53e2-8561-9f4fdfce4815\", \"offset\": 0.448, \"opacity\": 1.0, \"orientation\": \"+U across the nail. +V runs towards the free edge. +N faces out from the bed.\", \"placement\": \"Distal thumbnail\", \"placementRules\": {\"opposite\": null, \"phase\": \"resting\", \"pores\": \"unresolved\", \"position\": [0.448, 0.04, 0.412, 0.216], \"profile\": {\"bearing\": 2.1, \"count\": 29, \"solidTransmission\": {\"amount\": 0.668, \"referenceMm\": 0.57}, \"tip\": 0.749, \"warp\": 0.094}, \"seat\": \"3478798b-69f7-551d-afbc-2bc00cde22d7\", \"side\": 1, \"support\": null}, \"process\": \"study_skin_plate\", \"runs\": 29, \"settings\": {\"anisotropy\": 0.37, \"coat\": 0.051, \"subsurface\": 0.133, \"subsurfaceMm\": 0.31}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/5-1-layers-of-the-skin\", \"https://dermnetnz.org/cme/principles/examination-of-the-nails\", \"https://www.ncbi.nlm.nih.gov/sites/books/NBK534769/?report=printable\", \"https://dermnetnz.org/cme/principles/structure-of-the-epidermis\"], \"structure\": \"Longitudinal fluting, arch and unsupported free edge\", \"tones\": [\"bc8971\", \"cca284\", \"e7cdaa\", \"f5ebd9\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"d625075e-3dac-58c2-8163-82ea49d7f507\", \"warpFraction\": 0.094, \"widthCm\": 1.741}");
createNode bump2d -n "MaterialDigitPlateImpression";
	rename -uid "D54490EC-D940-9D67-7CB1-CAB961290168";
	setAttr ".bd" 0.019600000232458115;
createNode shadingEngine -n "MaterialDigitPlateCasting";
	rename -uid "D6CF71ED-1D4D-19AD-CBC6-D5A145029603";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "BA79B1B8-4E4E-6432-92C9-5EA3BC0D928A";
createNode polyCube -n "polyCube2";
	rename -uid "9047CE3C-7349-F49F-5B2A-11AF69FC8FB2";
	setAttr ".w" 1.741;
	setAttr ".h" 0.38302;
	setAttr ".d" 1.95;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel2";
	rename -uid "A7A2D64D-9047-7A7E-114B-6ABC70CB4945";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialDigitPlateRead";
	rename -uid "7373F329-2044-E0EB-0D9E-C6B1B647CEBC";
createNode ramp -n "MaterialSmallDigitBedBreadth";
	rename -uid "F12BE344-AA4A-7FC2-14C0-BDB5C4E02969";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSmallDigitBedBreadthFrame";
	rename -uid "9CDEB22A-CC4E-6D8C-38FF-A3ADB6EEFAE8";
createNode ramp -n "MaterialSmallDigitBedLength";
	rename -uid "D14D4F2E-DF45-D6C4-BD35-8480B6266635";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSmallDigitBedLengthFrame";
	rename -uid "13F70B27-5843-A852-131D-A983B27E9F30";
createNode noise -n "MaterialSmallDigitBedVascular";
	rename -uid "68EA2489-D741-6CCE-0ADB-6D8348605400";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSmallDigitBedVascularMatrix";
	rename -uid "C47E3140-A74F-1122-5C6B-979F5957185D";
	setAttr ".of" -type "float2" 0.042816162 0.93125916 ;
	setAttr ".r" -4.6000000000000005;
createNode noise -n "MaterialSmallDigitBedBasalMelanin";
	rename -uid "54151DB9-B649-AF2D-3F6A-D785491CED7E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.86000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSmallDigitBedBasalMelaninMatrix";
	rename -uid "F934CEED-5342-8D76-E7A6-ADA2D686A35E";
	setAttr ".re" -type "float2" 7 8 ;
	setAttr ".of" -type "float2" 0.27555847 0.32276917 ;
createNode noise -n "MaterialSmallDigitBedDriftTension";
	rename -uid "FCC2858F-1A4F-205F-D69F-90BC93D7DA8F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSmallDigitBedDriftTensionMatrix";
	rename -uid "627DE861-844F-49E1-4B8B-FDBB30B605E2";
	setAttr ".of" -type "float2" 0.70210266 0.31530762 ;
	setAttr ".r" -4.6000000000000005;
createNode noise -n "MaterialSmallDigitBedCorneum";
	rename -uid "7E2742E4-3643-3426-C23D-23A454848871";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSmallDigitBedCorneumMatrix";
	rename -uid "45A9DE6F-6A4A-5431-4615-4B94003C30EB";
	setAttr ".re" -type "float2" 122 145 ;
	setAttr ".of" -type "float2" 0.81007385 0.1580658 ;
createNode noise -n "MaterialSmallDigitBedLay";
	rename -uid "8655E0A6-C942-28EA-6C8F-9BAC9E3AA92D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSmallDigitBedLayMatrix";
	rename -uid "315D0CC5-0A4B-FFC4-56C9-15AA40DCACC9";
	setAttr ".re" -type "float2" 67 44 ;
	setAttr ".of" -type "float2" 0.94941711 0.71949768 ;
	setAttr ".r" 9.4;
createNode plusMinusAverage -n "MaterialSmallDigitBedArch";
	rename -uid "0FC8AE7C-1C44-22E6-FE50-A2894A6FF2EE";
	setAttr -s 2 ".i1[1]"  -0.5;
createNode multDL -n "MaterialSmallDigitBedArch0";
	rename -uid "AC945332-594D-53B9-F264-0BABCD4C083C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSmallDigitBedArchCurve";
	rename -uid "E56DC82F-F04F-DBA4-1565-B280FD2215AA";
createNode plusMinusAverage -n "MaterialSmallDigitBedDistal";
	rename -uid "2F40D784-6A4E-B23C-655A-4C8C5B26D206";
	setAttr -s 4 ".i1[3]"  0;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSmallDigitBedDistal0";
	rename -uid "F28696CF-8248-48E6-B136-3B903A999DE7";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialSmallDigitBedDistal1";
	rename -uid "8021C779-C54F-B51C-1149-5E873F5A5A44";
	setAttr ".i2" 0.512;
createNode multDL -n "MaterialSmallDigitBedDistal2";
	rename -uid "BC9AD897-0744-2DBA-9D28-53AA9AB9BE0C";
	setAttr ".i2" 0.066;
createNode plusMinusAverage -n "MaterialSmallDigitBedPlateGrowth";
	rename -uid "EA185CD7-FE45-9ECE-0B22-B8841834A5BC";
	setAttr -s 4 ".i1[3]"  0.026000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSmallDigitBedPlateGrowth0";
	rename -uid "CD64AE93-ED47-88D5-8A43-62951C7DD11A";
	setAttr ".i2" 0.926;
createNode multDL -n "MaterialSmallDigitBedPlateGrowth1";
	rename -uid "BD23E6C5-B145-E02E-DE35-5EB59A891AF2";
	setAttr ".i2" 0.043;
createNode multDL -n "MaterialSmallDigitBedPlateGrowth2";
	rename -uid "2D21FB24-6045-FC0A-D08E-8680C08B9844";
	setAttr ".i2" 0.009;
createNode clamp -n "MaterialSmallDigitBedLongFlutesLimit";
	rename -uid "4D096C27-0144-CA3D-D31C-E5A3B9C5C1E6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedLongFlutes";
	rename -uid "83C554C6-8E44-5B9D-03FC-F68F50807C68";
	setAttr ".in" 2;
	setAttr -s 162 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.0098661743104457855;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.014331729151308537;
	setAttr ".cel[2].ec" -type "float3" 0.61686456 0.61686456 0.61686456 ;
	setAttr ".cel[3].ep" 0.016013560816645622;
	setAttr ".cel[3].ec" -type "float3" 0.82248604 0.82248604 0.82248604 ;
	setAttr ".cel[4].ep" 0.01798536442220211;
	setAttr ".cel[4].ec" -type "float3" 0.52639109 0.52639109 0.52639109 ;
	setAttr ".cel[5].ep" 0.022798884660005569;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.042105119675397873;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.045856267213821411;
	setAttr ".cel[7].ec" -type "float3" 0.68200916 0.68200916 0.68200916 ;
	setAttr ".cel[8].ep" 0.047269035130739212;
	setAttr ".cel[8].ec" -type "float3" 0.90934557 0.90934557 0.90934557 ;
	setAttr ".cel[9].ep" 0.048925384879112244;
	setAttr ".cel[9].ec" -type "float3" 0.58198112 0.58198112 0.58198112 ;
	setAttr ".cel[10].ep" 0.052968829870223999;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.076040215790271759;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.080128483474254608;
	setAttr ".cel[12].ec" -type "float3" 0.5462895 0.5462895 0.5462895 ;
	setAttr ".cel[13].ep" 0.081668220460414886;
	setAttr ".cel[13].ec" -type "float3" 0.72838598 0.72838598 0.72838598 ;
	setAttr ".cel[14].ep" 0.083473429083824158;
	setAttr ".cel[14].ec" -type "float3" 0.46616703 0.46616703 0.46616703 ;
	setAttr ".cel[15].ep" 0.087880261242389679;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.1080065444111824;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.11182159185409546;
	setAttr ".cel[17].ec" -type "float3" 0.68588561 0.68588561 0.68588561 ;
	setAttr ".cel[18].ep" 0.11325842887163162;
	setAttr ".cel[18].ec" -type "float3" 0.91451412 0.91451412 0.91451412 ;
	setAttr ".cel[19].ep" 0.11494299024343491;
	setAttr ".cel[19].ec" -type "float3" 0.58528906 0.58528906 0.58528906 ;
	setAttr ".cel[20].ep" 0.11905531585216522;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.13759545981884003;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.1407335102558136;
	setAttr ".cel[22].ec" -type "float3" 0.65832961 0.65832961 0.65832961 ;
	setAttr ".cel[23].ep" 0.14191538095474243;
	setAttr ".cel[23].ec" -type "float3" 0.87777281 0.87777281 0.87777281 ;
	setAttr ".cel[24].ep" 0.14330101013183594;
	setAttr ".cel[24].ec" -type "float3" 0.56177461 0.56177461 0.56177461 ;
	setAttr ".cel[25].ep" 0.14668360352516174;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.17007546126842499;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.17411123216152191;
	setAttr ".cel[27].ec" -type "float3" 0.60956895 0.60956895 0.60956895 ;
	setAttr ".cel[28].ep" 0.17563121020793915;
	setAttr ".cel[28].ec" -type "float3" 0.81275856 0.81275856 0.81275856 ;
	setAttr ".cel[29].ep" 0.17741324007511139;
	setAttr ".cel[29].ec" -type "float3" 0.5201655 0.5201655 0.5201655 ;
	setAttr ".cel[30].ep" 0.18176349997520447;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.2008620947599411;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.20372289419174194;
	setAttr ".cel[32].ec" -type "float3" 0.59228611 0.59228611 0.59228611 ;
	setAttr ".cel[33].ep" 0.20480033755302429;
	setAttr ".cel[33].ec" -type "float3" 0.78971481 0.78971481 0.78971481 ;
	setAttr ".cel[34].ep" 0.20606355369091034;
	setAttr ".cel[34].ec" -type "float3" 0.50541747 0.50541747 0.50541747 ;
	setAttr ".cel[35].ep" 0.20914727449417114;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.2333342581987381;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.23741559684276581;
	setAttr ".cel[37].ec" -type "float3" 0.6520555 0.6520555 0.6520555 ;
	setAttr ".cel[38].ep" 0.23895274102687836;
	setAttr ".cel[38].ec" -type "float3" 0.8694073 0.8694073 0.8694073 ;
	setAttr ".cel[39].ep" 0.24075488746166229;
	setAttr ".cel[39].ec" -type "float3" 0.55642068 0.55642068 0.55642068 ;
	setAttr ".cel[40].ep" 0.24515426158905029;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.26066094636917114;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.26375684142112732;
	setAttr ".cel[42].ec" -type "float3" 0.65669644 0.65669644 0.65669644 ;
	setAttr ".cel[43].ep" 0.26492282748222351;
	setAttr ".cel[43].ec" -type "float3" 0.87559527 0.87559527 0.87559527 ;
	setAttr ".cel[44].ep" 0.26628986001014709;
	setAttr ".cel[44].ec" -type "float3" 0.560381 0.560381 0.560381 ;
	setAttr ".cel[45].ep" 0.26962700486183167;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.29072371125221252;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.29340249300003052;
	setAttr ".cel[47].ec" -type "float3" 0.56912982 0.56912982 0.56912982 ;
	setAttr ".cel[48].ep" 0.29441139101982117;
	setAttr ".cel[48].ec" -type "float3" 0.75883979 0.75883979 0.75883979 ;
	setAttr ".cel[49].ep" 0.29559421539306641;
	setAttr ".cel[49].ec" -type "float3" 0.48565745 0.48565745 0.48565745 ;
	setAttr ".cel[50].ep" 0.29848173260688782;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.32024157047271729;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.32412305474281311;
	setAttr ".cel[52].ec" -type "float3" 0.64846271 0.64846271 0.64846271 ;
	setAttr ".cel[53].ep" 0.32558491826057434;
	setAttr ".cel[53].ec" -type "float3" 0.86461699 0.86461699 0.86461699 ;
	setAttr ".cel[54].ep" 0.32729882001876831;
	setAttr ".cel[54].ec" -type "float3" 0.55335486 0.55335486 0.55335486 ;
	setAttr ".cel[55].ep" 0.33148273825645447;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.35502332448959351;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.35938650369644165;
	setAttr ".cel[57].ec" -type "float3" 0.71014899 0.71014899 0.71014899 ;
	setAttr ".cel[58].ep" 0.36102977395057678;
	setAttr ".cel[58].ec" -type "float3" 0.94686532 0.94686532 0.94686532 ;
	setAttr ".cel[59].ep" 0.36295637488365173;
	setAttr ".cel[59].ec" -type "float3" 0.60599381 0.60599381 0.60599381 ;
	setAttr ".cel[60].ep" 0.36765953898429871;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.39061465859413147;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.3937772810459137;
	setAttr ".cel[62].ec" -type "float3" 0.71405828 0.71405828 0.71405828 ;
	setAttr ".cel[63].ep" 0.3949684202671051;
	setAttr ".cel[63].ec" -type "float3" 0.95207769 0.95207769 0.95207769 ;
	setAttr ".cel[64].ep" 0.39636489748954773;
	setAttr ".cel[64].ec" -type "float3" 0.6093297 0.6093297 0.6093297 ;
	setAttr ".cel[65].ep" 0.3997739851474762;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.41425177454948425;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.41709193587303162;
	setAttr ".cel[67].ec" -type "float3" 0.55432761 0.55432761 0.55432761 ;
	setAttr ".cel[68].ep" 0.41816160082817078;
	setAttr ".cel[68].ec" -type "float3" 0.73910344 0.73910344 0.73910344 ;
	setAttr ".cel[69].ep" 0.419415682554245;
	setAttr ".cel[69].ec" -type "float3" 0.47302622 0.47302622 0.47302622 ;
	setAttr ".cel[70].ep" 0.422477126121521;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.44988244771957397;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.45415467023849487;
	setAttr ".cel[72].ec" -type "float3" 0.54507315 0.54507315 0.54507315 ;
	setAttr ".cel[73].ep" 0.45576369762420654;
	setAttr ".cel[73].ec" -type "float3" 0.7267642 0.7267642 0.7267642 ;
	setAttr ".cel[74].ep" 0.45765015482902527;
	setAttr ".cel[74].ec" -type "float3" 0.46512908 0.46512908 0.46512908 ;
	setAttr ".cel[75].ep" 0.46225526928901672;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.48405203223228455;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.48696929216384888;
	setAttr ".cel[77].ec" -type "float3" 0.51141256 0.51141256 0.51141256 ;
	setAttr ".cel[78].ep" 0.48806798458099365;
	setAttr ".cel[78].ec" -type "float3" 0.68188345 0.68188345 0.68188345 ;
	setAttr ".cel[79].ep" 0.48935610055923462;
	setAttr ".cel[79].ec" -type "float3" 0.43640539 0.43640539 0.43640539 ;
	setAttr ".cel[80].ep" 0.4925006628036499;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.51370745897293091;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.51645517349243164;
	setAttr ".cel[82].ec" -type "float3" 0.56744564 0.56744564 0.56744564 ;
	setAttr ".cel[83].ep" 0.51749002933502197;
	setAttr ".cel[83].ec" -type "float3" 0.75659418 0.75659418 0.75659418 ;
	setAttr ".cel[84].ep" 0.51870328187942505;
	setAttr ".cel[84].ec" -type "float3" 0.48422027 0.48422027 0.48422027 ;
	setAttr ".cel[85].ep" 0.52166509628295898;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.54146796464920044;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.54578560590744019;
	setAttr ".cel[87].ec" -type "float3" 0.69432545 0.69432545 0.69432545 ;
	setAttr ".cel[88].ep" 0.54741173982620239;
	setAttr ".cel[88].ec" -type "float3" 0.92576724 0.92576724 0.92576724 ;
	setAttr ".cel[89].ep" 0.54931825399398804;
	setAttr ".cel[89].ec" -type "float3" 0.59249103 0.59249103 0.59249103 ;
	setAttr ".cel[90].ep" 0.55397230386734009;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.57457953691482544;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.5783877968788147;
	setAttr ".cel[92].ec" -type "float3" 0.59247363 0.59247363 0.59247363 ;
	setAttr ".cel[93].ep" 0.5798221230506897;
	setAttr ".cel[93].ec" -type "float3" 0.78996485 0.78996485 0.78996485 ;
	setAttr ".cel[94].ep" 0.58150368928909302;
	setAttr ".cel[94].ec" -type "float3" 0.5055775 0.5055775 0.5055775 ;
	setAttr ".cel[95].ep" 0.58560872077941895;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.60087978839874268;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.6045001745223999;
	setAttr ".cel[97].ec" -type "float3" 0.66168898 0.66168898 0.66168898 ;
	setAttr ".cel[98].ep" 0.60586369037628174;
	setAttr ".cel[98].ec" -type "float3" 0.88225198 0.88225198 0.88225198 ;
	setAttr ".cel[99].ep" 0.60746228694915771;
	setAttr ".cel[99].ec" -type "float3" 0.5646413 0.5646413 0.5646413 ;
	setAttr ".cel[100].ep" 0.61136472225189209;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.63593477010726929;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.64011043310165405;
	setAttr ".cel[102].ec" -type "float3" 0.55443704 0.55443704 0.55443704 ;
	setAttr ".cel[103].ep" 0.64168310165405273;
	setAttr ".cel[103].ec" -type "float3" 0.73924941 0.73924941 0.73924941 ;
	setAttr ".cel[104].ep" 0.64352691173553467;
	setAttr ".cel[104].ec" -type "float3" 0.47311965 0.47311965 0.47311965 ;
	setAttr ".cel[105].ep" 0.64802795648574829;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.66487038135528564;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.66915100812911987;
	setAttr ".cel[107].ec" -type "float3" 0.62649256 0.62649256 0.62649256 ;
	setAttr ".cel[108].ep" 0.67076313495635986;
	setAttr ".cel[108].ec" -type "float3" 0.83532339 0.83532339 0.83532339 ;
	setAttr ".cel[109].ep" 0.67265331745147705;
	setAttr ".cel[109].ec" -type "float3" 0.53460699 0.53460699 0.53460699 ;
	setAttr ".cel[110].ep" 0.67726743221282959;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.70107322931289673;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.70397841930389404;
	setAttr ".cel[112].ec" -type "float3" 0.51729894 0.51729894 0.51729894 ;
	setAttr ".cel[113].ep" 0.70507258176803589;
	setAttr ".cel[113].ec" -type "float3" 0.6897319 0.6897319 0.6897319 ;
	setAttr ".cel[114].ep" 0.70635533332824707;
	setAttr ".cel[114].ec" -type "float3" 0.44142842 0.44142842 0.44142842 ;
	setAttr ".cel[115].ep" 0.70948690176010132;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.73150753974914551;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.73469918966293335;
	setAttr ".cel[117].ec" -type "float3" 0.54493958 0.54493958 0.54493958 ;
	setAttr ".cel[118].ep" 0.73590123653411865;
	setAttr ".cel[118].ec" -type "float3" 0.7265861 0.7265861 0.7265861 ;
	setAttr ".cel[119].ep" 0.73731052875518799;
	setAttr ".cel[119].ec" -type "float3" 0.46501508 0.46501508 0.46501508 ;
	setAttr ".cel[120].ep" 0.74075084924697876;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.7603113055229187;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.76421642303466797;
	setAttr ".cel[122].ec" -type "float3" 0.61245561 0.61245561 0.61245561 ;
	setAttr ".cel[123].ep" 0.76568722724914551;
	setAttr ".cel[123].ec" -type "float3" 0.81660748 0.81660748 0.81660748 ;
	setAttr ".cel[124].ep" 0.76741153001785278;
	setAttr ".cel[124].ec" -type "float3" 0.52262878 0.52262878 0.52262878 ;
	setAttr ".cel[125].ep" 0.77162092924118042;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.79010361433029175;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.79376465082168579;
	setAttr ".cel[127].ec" -type "float3" 0.54878807 0.54878807 0.54878807 ;
	setAttr ".cel[128].ep" 0.79514354467391968;
	setAttr ".cel[128].ec" -type "float3" 0.73171741 0.73171741 0.73171741 ;
	setAttr ".cel[129].ep" 0.79676008224487305;
	setAttr ".cel[129].ec" -type "float3" 0.46829915 0.46829915 0.46829915 ;
	setAttr ".cel[130].ep" 0.80070644617080688;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.82596480846405029;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.82981586456298828;
	setAttr ".cel[132].ec" -type "float3" 0.54522544 0.54522544 0.54522544 ;
	setAttr ".cel[133].ep" 0.83126628398895264;
	setAttr ".cel[133].ec" -type "float3" 0.72696728 0.72696728 0.72696728 ;
	setAttr ".cel[134].ep" 0.83296680450439453;
	setAttr ".cel[134].ec" -type "float3" 0.46525905 0.46525905 0.46525905 ;
	setAttr ".cel[135].ep" 0.83711796998977661;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.85272890329360962;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.85547167062759399;
	setAttr ".cel[137].ec" -type "float3" 0.70645154 0.70645154 0.70645154 ;
	setAttr ".cel[138].ep" 0.85650467872619629;
	setAttr ".cel[138].ec" -type "float3" 0.94193536 0.94193536 0.94193536 ;
	setAttr ".cel[139].ep" 0.85771578550338745;
	setAttr ".cel[139].ec" -type "float3" 0.60283864 0.60283864 0.60283864 ;
	setAttr ".cel[140].ep" 0.86067229509353638;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 0.88796317577362061;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[142].ep" 0.89235991239547729;
	setAttr ".cel[142].ec" -type "float3" 0.62557381 0.62557381 0.62557381 ;
	setAttr ".cel[143].ep" 0.8940158486366272;
	setAttr ".cel[143].ec" -type "float3" 0.8340984 0.8340984 0.8340984 ;
	setAttr ".cel[144].ep" 0.89595723152160645;
	setAttr ".cel[144].ec" -type "float3" 0.53382295 0.53382295 0.53382295 ;
	setAttr ".cel[145].ep" 0.90069657564163208;
	setAttr ".cel[145].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[146].ep" 0.91874659061431885;
	setAttr ".cel[146].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[147].ep" 0.92273461818695068;
	setAttr ".cel[147].ec" -type "float3" 0.54404014 0.54404014 0.54404014 ;
	setAttr ".cel[148].ep" 0.92423665523529053;
	setAttr ".cel[148].ec" -type "float3" 0.72538686 0.72538686 0.72538686 ;
	setAttr ".cel[149].ep" 0.92599761486053467;
	setAttr ".cel[149].ec" -type "float3" 0.46424758 0.46424758 0.46424758 ;
	setAttr ".cel[150].ep" 0.93029642105102539;
	setAttr ".cel[150].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[151].ep" 0.94685947895050049;
	setAttr ".cel[151].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[152].ep" 0.94963866472244263;
	setAttr ".cel[152].ec" -type "float3" 0.54747349 0.54747349 0.54747349 ;
	setAttr ".cel[153].ep" 0.95068538188934326;
	setAttr ".cel[153].ec" -type "float3" 0.72996461 0.72996461 0.72996461 ;
	setAttr ".cel[154].ep" 0.951912522315979;
	setAttr ".cel[154].ec" -type "float3" 0.46717736 0.46717736 0.46717736 ;
	setAttr ".cel[155].ep" 0.95490825176239014;
	setAttr ".cel[155].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[156].ep" 0.98084038496017456;
	setAttr ".cel[156].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[157].ep" 0.98379921913146973;
	setAttr ".cel[157].ec" -type "float3" 0.61097842 0.61097842 0.61097842 ;
	setAttr ".cel[158].ep" 0.98491364717483521;
	setAttr ".cel[158].ec" -type "float3" 0.8146379 0.8146379 0.8146379 ;
	setAttr ".cel[159].ep" 0.98622012138366699;
	setAttr ".cel[159].ec" -type "float3" 0.52136827 0.52136827 0.52136827 ;
	setAttr ".cel[160].ep" 0.98940956592559814;
	setAttr ".cel[160].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[161].ep" 1;
	setAttr ".cel[161].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialSmallDigitBedCornerCut";
	rename -uid "93703F1E-1E45-35DC-A93F-AABE7A080390";
createNode plusMinusAverage -n "MaterialSmallDigitBedRising";
	rename -uid "CC70D20F-3946-65A0-8B56-DF94AA64707F";
	setAttr -s 2 ".i1[1]"  -0.495;
createNode multDL -n "MaterialSmallDigitBedRising0";
	rename -uid "AC4C0DC4-0F41-4946-364C-E59557ECAB63";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSmallDigitBedShoulder";
	rename -uid "EB4E29B6-4742-7999-DC68-60A5DC7B3F80";
createNode plusMinusAverage -n "MaterialSmallDigitBedShape";
	rename -uid "82C3FDB7-CB40-BB93-3A3C-7E9CF47AE4B2";
	setAttr -s 5 ".i1[4]"  -0.064000003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSmallDigitBedShape0";
	rename -uid "6C369E23-9D47-8E86-8940-33BEC76494B3";
	setAttr ".i2" 23.1;
createNode multDL -n "MaterialSmallDigitBedShape1";
	rename -uid "FBF186BF-1243-FDDE-1FD4-4AAB35524966";
	setAttr ".i2" 4.43;
createNode multDL -n "MaterialSmallDigitBedShape2";
	rename -uid "89918066-0741-B654-1DEE-839ADEAD99A9";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialSmallDigitBedShape3";
	rename -uid "B4236296-C94D-60CE-26FB-509836427E88";
	setAttr ".i2" 0.031;
createNode plusMinusAverage -n "MaterialSmallDigitBedPerimeterHalf";
	rename -uid "03CD4AF9-9B43-8CC4-6D26-B689F2763FCF";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialSmallDigitBedPerimeterHalf0";
	rename -uid "C2C45104-4F44-F921-8FA4-059E9D3B432D";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialSmallDigitBedPerimeterLimit";
	rename -uid "43055C29-BD49-7F3C-2DE5-F3881E283753";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedPerimeter";
	rename -uid "BD48D3F3-2D4F-4586-AAD7-93A865A22792";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.49399998784065247;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.50599998235702515;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSmallDigitBedEndBedLimit";
	rename -uid "5C288698-A94D-1D30-4027-54B09ED31664";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedEndBed";
	rename -uid "82707A2B-554B-76AC-3116-49B7288AB7DC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.82200002670288086;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.83399999141693115;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialSmallDigitBedBedEnd";
	rename -uid "902DFC17-2C4D-5FC7-075B-0C95966BAA20";
createNode clamp -n "MaterialSmallDigitBedOccupiedLimit";
	rename -uid "D65B8FC3-DC44-2F64-88DC-F7B63161BA9A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedOccupied";
	rename -uid "8CDC4C68-DA4B-9AEE-F2A5-D68C76D562E5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.93000000715255737;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialSmallDigitBedPaleMoonX";
	rename -uid "9334C13F-F24C-73AF-BD9E-9AAC97D4B858";
	setAttr -s 3 ".i1[2]"  -1.12489927;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitBedPaleMoonX0";
	rename -uid "6CD94431-174B-E1C1-D15A-C899F3D4DE63";
	setAttr ".i2" 2.4252527456356381;
createNode multDL -n "MaterialSmallDigitBedPaleMoonX1";
	rename -uid "6E30DE10-0846-076D-8C6A-8A85727A2457";
	setAttr ".i2" -0.19513120274661536;
createNode plusMinusAverage -n "MaterialSmallDigitBedPaleMoonY";
	rename -uid "0643F65C-1144-37B4-F5CF-6B8E8FE0C905";
	setAttr -s 3 ".i1[2]"  -0.40946323;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitBedPaleMoonY0";
	rename -uid "C52CD368-A54B-59F0-7E07-888C2E4312B4";
	setAttr ".i2" 0.51082117406916494;
createNode multDL -n "MaterialSmallDigitBedPaleMoonY1";
	rename -uid "F1DDA883-DA40-CDB5-E578-2CB6A03B38D0";
	setAttr ".i2" 6.3489100538614469;
createNode multDL -n "MaterialSmallDigitBedPaleMoonUU";
	rename -uid "EC344196-1845-98A8-01E7-49A50C9FC306";
createNode multDL -n "MaterialSmallDigitBedPaleMoonVV";
	rename -uid "2DECAD2C-8047-A037-4445-5AB5F00494BC";
createNode plusMinusAverage -n "MaterialSmallDigitBedPaleMoonRadius";
	rename -uid "5EB6A0DF-B649-5155-1799-FA98C9EF1181";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitBedPaleMoonRadius0";
	rename -uid "BFFA002A-394A-303D-692C-24A4713EC5F4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSmallDigitBedPaleMoonRadius1";
	rename -uid "15279C6B-8A4D-3BCC-5392-28A70E43EB3D";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSmallDigitBedLunulaHalf";
	rename -uid "83615E71-5C40-938F-492F-F4A7057FB943";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialSmallDigitBedLunulaHalf0";
	rename -uid "67B988A3-664C-05E3-8F24-A1A637A871AB";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialSmallDigitBedLunulaLimit";
	rename -uid "1FDCB51A-0745-F9A6-E5D3-A398C7632372";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedLunula";
	rename -uid "10B73CB7-2E41-26EF-FFDF-DBA252B64009";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.55849999189376831;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSmallDigitBedJoinLimit";
	rename -uid "681CAB74-314B-9292-4D3B-D29ADB2609E7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedJoin";
	rename -uid "A77773E4-C84C-BE6C-FB35-3F8F4FC20E6D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.76800000667572021;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.82800000905990601;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.87300002574920654;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode noise -n "MaterialSmallDigitBedNarrowPink";
	rename -uid "ECA88785-6748-4D59-C3FE-3CB381C36107";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.88999998569488525;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSmallDigitBedNarrowPinkMatrix";
	rename -uid "6EC4F1FA-D742-84C4-FB64-8A892D5C6E33";
	setAttr ".re" -type "float2" 19 5 ;
	setAttr ".of" -type "float2" 0.63195801 0.25360107 ;
createNode plusMinusAverage -n "MaterialSmallDigitBedDermalRed";
	rename -uid "3146E59E-3C4F-D5C1-0921-038429BAA691";
	setAttr -s 6 ".i1[5]"  0.30199999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialSmallDigitBedDermalRed0";
	rename -uid "56C2A358-CA48-0C16-39A3-6693156D7FB2";
	setAttr ".i2" -0.324;
createNode multDL -n "MaterialSmallDigitBedDermalRed1";
	rename -uid "2364659E-F346-3C96-F048-689BA374FD2D";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialSmallDigitBedDermalRed2";
	rename -uid "6830FAA3-B34D-B211-C9F4-BCBDE1EED7E4";
	setAttr ".i2" 0.388;
createNode multDL -n "MaterialSmallDigitBedDermalRed3";
	rename -uid "329A4C9E-C34B-59BE-A338-FE8658720F2F";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialSmallDigitBedDermalRed4";
	rename -uid "9FBC5030-1746-3EA4-80BD-23A9F23A22DB";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "MaterialSmallDigitBedSoftBed";
	rename -uid "1C4817C8-4E40-41C6-AC56-5BB0456696A1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSmallDigitBedSoftBed0";
	rename -uid "A8CFC65F-C844-0DCB-3CB9-0AB287F6AA70";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialSmallDigitBedSoftBed1";
	rename -uid "C1D52E8A-8B47-73FC-507E-F2B2B6344C6D";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSmallDigitBedSoftBed2";
	rename -uid "CDC72936-4641-4829-BF63-C395FBA29333";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "MaterialSmallDigitBedNap";
	rename -uid "1FCFE5F3-5C4E-3B20-83CD-D7A864178A24";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitBedNap0";
	rename -uid "3B04DEDA-F940-81B6-4AA3-068CD39101D8";
	setAttr ".i2" 0.77;
createNode multDL -n "MaterialSmallDigitBedNap1";
	rename -uid "52DC6C2B-EB4E-4FC5-8377-E58803E13930";
	setAttr ".i2" 0.23;
createNode clamp -n "MaterialSmallDigitBedColourInputLimit";
	rename -uid "61B4746C-3348-6C7E-0EC2-848FBD8A2E98";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSmallDigitBedReliefInputLimit";
	rename -uid "5763CC77-A04E-87A6-808D-20B5EC8D3297";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSmallDigitBedFinishInputLimit";
	rename -uid "9A68301D-A141-B29E-44FC-65BBEA68CF26";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitBedBody";
	rename -uid "61C38005-D543-0441-47F7-0EBE9691E236";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.072271854 0.015996294 0.014443844 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.23455058 0.046665087 0.038204372 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.41254261 0.12477182 0.082282707 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.76815116 0.3662526 0.22696587 ;
createNode ramp -n "MaterialSmallDigitBedFinish";
	rename -uid "C00A1947-D44E-6D97-342E-FE99256186B3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode ramp -n "MaterialSmallDigitBedFieldSection";
	rename -uid "DF8F4869-C346-4EDF-DD7A-D3A0D98A8720";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSmallDigitBed";
	rename -uid "305D2336-6644-EBD7-190E-1FACC944B8B6";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 0.94000000000000006 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.3699999999999999 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.018 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 5.712 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 0.483 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.077 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3990000486373901;
	setAttr ".specular_anisotropy" 0.14499999582767487;
	setAttr ".subsurface" 0.42199999094009399;
	setAttr ".subsurface_scale" 0.083;
	setAttr ".coat" 0.027000000700354576;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"NailUnit\", \"cm\": [0.9400000000000001, 1.3699999999999999, 0.018], \"componentUuid\": \"5e6103d8-4225-5be1-90a0-913b0bdb6d70\", \"composition\": \"Nail bed and translucent plate viewed from above\", \"coverageMode\": \"cutout\", \"depthCm\": 0.018, \"digest\": \"098b3be6ce197a72c7c827315a184159c40fcb32c47a853946a3018835d3f892\", \"domain\": \"surfaceHeight\", \"evidence\": \"The nail sits on a longitudinally ridged bed. The distal portion of the matrix shows through the plate. The nail bed and hard translucent plate share a local frame. The opaque support ends before the plate. Transfer properties and thicknesses are authored. The rest-space preview is not a combined lit rendering.\", \"family\": \"Nail unit\", \"fineMm\": 0.077, \"finish\": \"Pigment ends at the attached margin\", \"heightCm\": 1.3699999999999999, \"high\": 0.58, \"ior\": 1.399, \"key\": \"SmallDigitBed\", \"largeMm\": 5.712, \"layerUuid\": \"1af0354a-e233-56f0-ab22-6002840d7a00\", \"liquid\": false, \"low\": 0.27, \"midMm\": 0.483, \"name\": \"little fingernail, soft nail bed\", \"objectUuid\": \"0ba6d3ea-df3c-5f3b-977e-f41ec4f20d7e\", \"offset\": 0.466, \"opacity\": 1.0, \"orientation\": \"+U across the nail. +V runs towards the free edge. +N faces out from the bed.\", \"placement\": \"Distal little fingernail\", \"placementRules\": {\"opposite\": null, \"phase\": \"resting\", \"pores\": \"unresolved\", \"position\": [0.466, 0.027, 0.411, 0.157], \"profile\": {\"bearing\": -4.6, \"count\": 32, \"tip\": 0.828, \"warp\": 0.094}, \"seat\": \"68376e1b-d3d9-51f1-98a9-eacfb9c2f630\", \"side\": 1, \"support\": null}, \"process\": \"study_skin_bed\", \"runs\": 32, \"settings\": {\"anisotropy\": 0.145, \"coat\": 0.027, \"subsurface\": 0.422, \"subsurfaceMm\": 0.83}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/5-1-layers-of-the-skin\", \"https://dermnetnz.org/cme/principles/examination-of-the-nails\", \"https://www.ncbi.nlm.nih.gov/sites/books/NBK534769/?report=printable\", \"https://dermnetnz.org/cme/principles/structure-of-the-epidermis\"], \"structure\": \"Pale proximal lunula crossing the longitudinal ridges\", \"tones\": [\"4c2220\", \"853d37\", \"ac6351\", \"e3a383\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"7df272f7-e54a-5345-9c43-e1004213fc01\", \"warpFraction\": 0.094, \"widthCm\": 0.9400000000000001}");
createNode bump2d -n "MaterialSmallDigitBedImpression";
	rename -uid "E7BE38A3-E94A-EEDE-3850-508DC8131F7E";
	setAttr ".bd" 0.017999999225139618;
createNode shadingEngine -n "MaterialSmallDigitBedCasting";
	rename -uid "0ECED6D1-3B43-4510-CCAA-B99B0A961279";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "028109F5-A24F-BB7F-C0CA-04868BEDB83C";
createNode polyCube -n "polyCube3";
	rename -uid "AFA8DCE8-D248-6601-7376-2697654B0B62";
	setAttr ".w" 0.94000000000000006;
	setAttr ".h" 0.2068;
	setAttr ".d" 1.3699999999999999;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel3";
	rename -uid "E590E289-5F44-3FB6-2AD1-349D3D6E3964";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSmallDigitBedRead";
	rename -uid "1E7074E0-9248-A026-E177-8384B65934AF";
createNode ramp -n "MaterialSmallDigitPlateBreadth";
	rename -uid "EC70E8A3-8A45-2DF4-EB3D-CB9CFEFD48F3";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSmallDigitPlateBreadthFrame";
	rename -uid "6845A085-CA4B-105E-06F2-0A95A92CF6F5";
createNode ramp -n "MaterialSmallDigitPlateLength";
	rename -uid "C48538CD-C142-63D5-EC74-329EEFD1101F";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSmallDigitPlateLengthFrame";
	rename -uid "5035BF05-C943-83D9-917D-8B943132F376";
createNode noise -n "MaterialSmallDigitPlateVascular";
	rename -uid "052C770A-E147-543C-4A3C-FEBCFCABE530";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSmallDigitPlateVascularMatrix";
	rename -uid "C554C433-4C42-E65E-2B1E-1194C1553388";
	setAttr ".of" -type "float2" 0.042816162 0.93125916 ;
	setAttr ".r" -4.6000000000000005;
createNode noise -n "MaterialSmallDigitPlateBasalMelanin";
	rename -uid "C9FE015A-7945-12A0-BF98-FF92E53A9B96";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.86000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSmallDigitPlateBasalMelaninMatrix";
	rename -uid "22747DA1-FC45-4B4E-DE74-5D8FA5172968";
	setAttr ".re" -type "float2" 7 8 ;
	setAttr ".of" -type "float2" 0.27555847 0.32276917 ;
createNode noise -n "MaterialSmallDigitPlateDriftTension";
	rename -uid "F2E6E1E6-D34D-258F-4976-EC985ACB770B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSmallDigitPlateDriftTensionMatrix";
	rename -uid "4000490C-594A-0012-9A4E-088A22D2161A";
	setAttr ".of" -type "float2" 0.70210266 0.31530762 ;
	setAttr ".r" -4.6000000000000005;
createNode noise -n "MaterialSmallDigitPlateCorneum";
	rename -uid "9306A628-1F41-87AA-D26A-478FBBB03328";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSmallDigitPlateCorneumMatrix";
	rename -uid "8FE1ACDD-3847-AD2E-59FC-C889E240E848";
	setAttr ".re" -type "float2" 122 145 ;
	setAttr ".of" -type "float2" 0.81007385 0.1580658 ;
createNode noise -n "MaterialSmallDigitPlateLay";
	rename -uid "5D01E1FB-B142-2C1C-5B4D-58904541AD04";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSmallDigitPlateLayMatrix";
	rename -uid "0106902D-1949-55F8-2E39-82A66726BEFB";
	setAttr ".re" -type "float2" 67 44 ;
	setAttr ".of" -type "float2" 0.94941711 0.71949768 ;
	setAttr ".r" 9.4;
createNode plusMinusAverage -n "MaterialSmallDigitPlateArch";
	rename -uid "63DB8C7F-404B-091A-4E4D-809336770FE0";
	setAttr -s 2 ".i1[1]"  -0.5;
createNode multDL -n "MaterialSmallDigitPlateArch0";
	rename -uid "9F366C90-214D-1A2C-74FB-C89E230B10FC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSmallDigitPlateArchCurve";
	rename -uid "8EAA8EC3-E342-232E-2B4C-14B35D6B5C67";
createNode plusMinusAverage -n "MaterialSmallDigitPlateDistal";
	rename -uid "B02AFA91-F347-9920-38A5-E29D474B3801";
	setAttr -s 4 ".i1[3]"  0;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSmallDigitPlateDistal0";
	rename -uid "D40E2EE1-C949-FCA3-FB0D-7B8A041A6F01";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialSmallDigitPlateDistal1";
	rename -uid "46FE81C7-284C-45C8-56DD-AEA6F77C5E10";
	setAttr ".i2" 0.512;
createNode multDL -n "MaterialSmallDigitPlateDistal2";
	rename -uid "DF47170D-B64C-CF6C-73D9-5D97AF2B7162";
	setAttr ".i2" 0.066;
createNode plusMinusAverage -n "MaterialSmallDigitPlatePlateGrowth";
	rename -uid "796C9A79-E848-2F26-776C-8CA5ED594A1D";
	setAttr -s 4 ".i1[3]"  0.026000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSmallDigitPlatePlateGrowth0";
	rename -uid "AAC19C30-1145-D103-208C-BE94F6872DB3";
	setAttr ".i2" 0.926;
createNode multDL -n "MaterialSmallDigitPlatePlateGrowth1";
	rename -uid "C68F2D25-9844-D641-3B71-1EB1112D96CB";
	setAttr ".i2" 0.043;
createNode multDL -n "MaterialSmallDigitPlatePlateGrowth2";
	rename -uid "A525D063-6D41-F00B-A703-D6B43AAE09E3";
	setAttr ".i2" 0.009;
createNode clamp -n "MaterialSmallDigitPlateLongFlutesLimit";
	rename -uid "55292E6D-6845-80E4-860E-70842579091C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlateLongFlutes";
	rename -uid "8EEEBAA6-1B44-7785-010D-758EF27F0DD8";
	setAttr ".in" 2;
	setAttr -s 162 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.0098661743104457855;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.014331729151308537;
	setAttr ".cel[2].ec" -type "float3" 0.61686456 0.61686456 0.61686456 ;
	setAttr ".cel[3].ep" 0.016013560816645622;
	setAttr ".cel[3].ec" -type "float3" 0.82248604 0.82248604 0.82248604 ;
	setAttr ".cel[4].ep" 0.01798536442220211;
	setAttr ".cel[4].ec" -type "float3" 0.52639109 0.52639109 0.52639109 ;
	setAttr ".cel[5].ep" 0.022798884660005569;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.042105119675397873;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.045856267213821411;
	setAttr ".cel[7].ec" -type "float3" 0.68200916 0.68200916 0.68200916 ;
	setAttr ".cel[8].ep" 0.047269035130739212;
	setAttr ".cel[8].ec" -type "float3" 0.90934557 0.90934557 0.90934557 ;
	setAttr ".cel[9].ep" 0.048925384879112244;
	setAttr ".cel[9].ec" -type "float3" 0.58198112 0.58198112 0.58198112 ;
	setAttr ".cel[10].ep" 0.052968829870223999;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.076040215790271759;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.080128483474254608;
	setAttr ".cel[12].ec" -type "float3" 0.5462895 0.5462895 0.5462895 ;
	setAttr ".cel[13].ep" 0.081668220460414886;
	setAttr ".cel[13].ec" -type "float3" 0.72838598 0.72838598 0.72838598 ;
	setAttr ".cel[14].ep" 0.083473429083824158;
	setAttr ".cel[14].ec" -type "float3" 0.46616703 0.46616703 0.46616703 ;
	setAttr ".cel[15].ep" 0.087880261242389679;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.1080065444111824;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.11182159185409546;
	setAttr ".cel[17].ec" -type "float3" 0.68588561 0.68588561 0.68588561 ;
	setAttr ".cel[18].ep" 0.11325842887163162;
	setAttr ".cel[18].ec" -type "float3" 0.91451412 0.91451412 0.91451412 ;
	setAttr ".cel[19].ep" 0.11494299024343491;
	setAttr ".cel[19].ec" -type "float3" 0.58528906 0.58528906 0.58528906 ;
	setAttr ".cel[20].ep" 0.11905531585216522;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.13759545981884003;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.1407335102558136;
	setAttr ".cel[22].ec" -type "float3" 0.65832961 0.65832961 0.65832961 ;
	setAttr ".cel[23].ep" 0.14191538095474243;
	setAttr ".cel[23].ec" -type "float3" 0.87777281 0.87777281 0.87777281 ;
	setAttr ".cel[24].ep" 0.14330101013183594;
	setAttr ".cel[24].ec" -type "float3" 0.56177461 0.56177461 0.56177461 ;
	setAttr ".cel[25].ep" 0.14668360352516174;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.17007546126842499;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.17411123216152191;
	setAttr ".cel[27].ec" -type "float3" 0.60956895 0.60956895 0.60956895 ;
	setAttr ".cel[28].ep" 0.17563121020793915;
	setAttr ".cel[28].ec" -type "float3" 0.81275856 0.81275856 0.81275856 ;
	setAttr ".cel[29].ep" 0.17741324007511139;
	setAttr ".cel[29].ec" -type "float3" 0.5201655 0.5201655 0.5201655 ;
	setAttr ".cel[30].ep" 0.18176349997520447;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.2008620947599411;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.20372289419174194;
	setAttr ".cel[32].ec" -type "float3" 0.59228611 0.59228611 0.59228611 ;
	setAttr ".cel[33].ep" 0.20480033755302429;
	setAttr ".cel[33].ec" -type "float3" 0.78971481 0.78971481 0.78971481 ;
	setAttr ".cel[34].ep" 0.20606355369091034;
	setAttr ".cel[34].ec" -type "float3" 0.50541747 0.50541747 0.50541747 ;
	setAttr ".cel[35].ep" 0.20914727449417114;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.2333342581987381;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.23741559684276581;
	setAttr ".cel[37].ec" -type "float3" 0.6520555 0.6520555 0.6520555 ;
	setAttr ".cel[38].ep" 0.23895274102687836;
	setAttr ".cel[38].ec" -type "float3" 0.8694073 0.8694073 0.8694073 ;
	setAttr ".cel[39].ep" 0.24075488746166229;
	setAttr ".cel[39].ec" -type "float3" 0.55642068 0.55642068 0.55642068 ;
	setAttr ".cel[40].ep" 0.24515426158905029;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.26066094636917114;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.26375684142112732;
	setAttr ".cel[42].ec" -type "float3" 0.65669644 0.65669644 0.65669644 ;
	setAttr ".cel[43].ep" 0.26492282748222351;
	setAttr ".cel[43].ec" -type "float3" 0.87559527 0.87559527 0.87559527 ;
	setAttr ".cel[44].ep" 0.26628986001014709;
	setAttr ".cel[44].ec" -type "float3" 0.560381 0.560381 0.560381 ;
	setAttr ".cel[45].ep" 0.26962700486183167;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.29072371125221252;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.29340249300003052;
	setAttr ".cel[47].ec" -type "float3" 0.56912982 0.56912982 0.56912982 ;
	setAttr ".cel[48].ep" 0.29441139101982117;
	setAttr ".cel[48].ec" -type "float3" 0.75883979 0.75883979 0.75883979 ;
	setAttr ".cel[49].ep" 0.29559421539306641;
	setAttr ".cel[49].ec" -type "float3" 0.48565745 0.48565745 0.48565745 ;
	setAttr ".cel[50].ep" 0.29848173260688782;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.32024157047271729;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.32412305474281311;
	setAttr ".cel[52].ec" -type "float3" 0.64846271 0.64846271 0.64846271 ;
	setAttr ".cel[53].ep" 0.32558491826057434;
	setAttr ".cel[53].ec" -type "float3" 0.86461699 0.86461699 0.86461699 ;
	setAttr ".cel[54].ep" 0.32729882001876831;
	setAttr ".cel[54].ec" -type "float3" 0.55335486 0.55335486 0.55335486 ;
	setAttr ".cel[55].ep" 0.33148273825645447;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.35502332448959351;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.35938650369644165;
	setAttr ".cel[57].ec" -type "float3" 0.71014899 0.71014899 0.71014899 ;
	setAttr ".cel[58].ep" 0.36102977395057678;
	setAttr ".cel[58].ec" -type "float3" 0.94686532 0.94686532 0.94686532 ;
	setAttr ".cel[59].ep" 0.36295637488365173;
	setAttr ".cel[59].ec" -type "float3" 0.60599381 0.60599381 0.60599381 ;
	setAttr ".cel[60].ep" 0.36765953898429871;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.39061465859413147;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.3937772810459137;
	setAttr ".cel[62].ec" -type "float3" 0.71405828 0.71405828 0.71405828 ;
	setAttr ".cel[63].ep" 0.3949684202671051;
	setAttr ".cel[63].ec" -type "float3" 0.95207769 0.95207769 0.95207769 ;
	setAttr ".cel[64].ep" 0.39636489748954773;
	setAttr ".cel[64].ec" -type "float3" 0.6093297 0.6093297 0.6093297 ;
	setAttr ".cel[65].ep" 0.3997739851474762;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.41425177454948425;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.41709193587303162;
	setAttr ".cel[67].ec" -type "float3" 0.55432761 0.55432761 0.55432761 ;
	setAttr ".cel[68].ep" 0.41816160082817078;
	setAttr ".cel[68].ec" -type "float3" 0.73910344 0.73910344 0.73910344 ;
	setAttr ".cel[69].ep" 0.419415682554245;
	setAttr ".cel[69].ec" -type "float3" 0.47302622 0.47302622 0.47302622 ;
	setAttr ".cel[70].ep" 0.422477126121521;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.44988244771957397;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.45415467023849487;
	setAttr ".cel[72].ec" -type "float3" 0.54507315 0.54507315 0.54507315 ;
	setAttr ".cel[73].ep" 0.45576369762420654;
	setAttr ".cel[73].ec" -type "float3" 0.7267642 0.7267642 0.7267642 ;
	setAttr ".cel[74].ep" 0.45765015482902527;
	setAttr ".cel[74].ec" -type "float3" 0.46512908 0.46512908 0.46512908 ;
	setAttr ".cel[75].ep" 0.46225526928901672;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.48405203223228455;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.48696929216384888;
	setAttr ".cel[77].ec" -type "float3" 0.51141256 0.51141256 0.51141256 ;
	setAttr ".cel[78].ep" 0.48806798458099365;
	setAttr ".cel[78].ec" -type "float3" 0.68188345 0.68188345 0.68188345 ;
	setAttr ".cel[79].ep" 0.48935610055923462;
	setAttr ".cel[79].ec" -type "float3" 0.43640539 0.43640539 0.43640539 ;
	setAttr ".cel[80].ep" 0.4925006628036499;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.51370745897293091;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.51645517349243164;
	setAttr ".cel[82].ec" -type "float3" 0.56744564 0.56744564 0.56744564 ;
	setAttr ".cel[83].ep" 0.51749002933502197;
	setAttr ".cel[83].ec" -type "float3" 0.75659418 0.75659418 0.75659418 ;
	setAttr ".cel[84].ep" 0.51870328187942505;
	setAttr ".cel[84].ec" -type "float3" 0.48422027 0.48422027 0.48422027 ;
	setAttr ".cel[85].ep" 0.52166509628295898;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.54146796464920044;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.54578560590744019;
	setAttr ".cel[87].ec" -type "float3" 0.69432545 0.69432545 0.69432545 ;
	setAttr ".cel[88].ep" 0.54741173982620239;
	setAttr ".cel[88].ec" -type "float3" 0.92576724 0.92576724 0.92576724 ;
	setAttr ".cel[89].ep" 0.54931825399398804;
	setAttr ".cel[89].ec" -type "float3" 0.59249103 0.59249103 0.59249103 ;
	setAttr ".cel[90].ep" 0.55397230386734009;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.57457953691482544;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.5783877968788147;
	setAttr ".cel[92].ec" -type "float3" 0.59247363 0.59247363 0.59247363 ;
	setAttr ".cel[93].ep" 0.5798221230506897;
	setAttr ".cel[93].ec" -type "float3" 0.78996485 0.78996485 0.78996485 ;
	setAttr ".cel[94].ep" 0.58150368928909302;
	setAttr ".cel[94].ec" -type "float3" 0.5055775 0.5055775 0.5055775 ;
	setAttr ".cel[95].ep" 0.58560872077941895;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.60087978839874268;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.6045001745223999;
	setAttr ".cel[97].ec" -type "float3" 0.66168898 0.66168898 0.66168898 ;
	setAttr ".cel[98].ep" 0.60586369037628174;
	setAttr ".cel[98].ec" -type "float3" 0.88225198 0.88225198 0.88225198 ;
	setAttr ".cel[99].ep" 0.60746228694915771;
	setAttr ".cel[99].ec" -type "float3" 0.5646413 0.5646413 0.5646413 ;
	setAttr ".cel[100].ep" 0.61136472225189209;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.63593477010726929;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.64011043310165405;
	setAttr ".cel[102].ec" -type "float3" 0.55443704 0.55443704 0.55443704 ;
	setAttr ".cel[103].ep" 0.64168310165405273;
	setAttr ".cel[103].ec" -type "float3" 0.73924941 0.73924941 0.73924941 ;
	setAttr ".cel[104].ep" 0.64352691173553467;
	setAttr ".cel[104].ec" -type "float3" 0.47311965 0.47311965 0.47311965 ;
	setAttr ".cel[105].ep" 0.64802795648574829;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.66487038135528564;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.66915100812911987;
	setAttr ".cel[107].ec" -type "float3" 0.62649256 0.62649256 0.62649256 ;
	setAttr ".cel[108].ep" 0.67076313495635986;
	setAttr ".cel[108].ec" -type "float3" 0.83532339 0.83532339 0.83532339 ;
	setAttr ".cel[109].ep" 0.67265331745147705;
	setAttr ".cel[109].ec" -type "float3" 0.53460699 0.53460699 0.53460699 ;
	setAttr ".cel[110].ep" 0.67726743221282959;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.70107322931289673;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.70397841930389404;
	setAttr ".cel[112].ec" -type "float3" 0.51729894 0.51729894 0.51729894 ;
	setAttr ".cel[113].ep" 0.70507258176803589;
	setAttr ".cel[113].ec" -type "float3" 0.6897319 0.6897319 0.6897319 ;
	setAttr ".cel[114].ep" 0.70635533332824707;
	setAttr ".cel[114].ec" -type "float3" 0.44142842 0.44142842 0.44142842 ;
	setAttr ".cel[115].ep" 0.70948690176010132;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.73150753974914551;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.73469918966293335;
	setAttr ".cel[117].ec" -type "float3" 0.54493958 0.54493958 0.54493958 ;
	setAttr ".cel[118].ep" 0.73590123653411865;
	setAttr ".cel[118].ec" -type "float3" 0.7265861 0.7265861 0.7265861 ;
	setAttr ".cel[119].ep" 0.73731052875518799;
	setAttr ".cel[119].ec" -type "float3" 0.46501508 0.46501508 0.46501508 ;
	setAttr ".cel[120].ep" 0.74075084924697876;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.7603113055229187;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.76421642303466797;
	setAttr ".cel[122].ec" -type "float3" 0.61245561 0.61245561 0.61245561 ;
	setAttr ".cel[123].ep" 0.76568722724914551;
	setAttr ".cel[123].ec" -type "float3" 0.81660748 0.81660748 0.81660748 ;
	setAttr ".cel[124].ep" 0.76741153001785278;
	setAttr ".cel[124].ec" -type "float3" 0.52262878 0.52262878 0.52262878 ;
	setAttr ".cel[125].ep" 0.77162092924118042;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.79010361433029175;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.79376465082168579;
	setAttr ".cel[127].ec" -type "float3" 0.54878807 0.54878807 0.54878807 ;
	setAttr ".cel[128].ep" 0.79514354467391968;
	setAttr ".cel[128].ec" -type "float3" 0.73171741 0.73171741 0.73171741 ;
	setAttr ".cel[129].ep" 0.79676008224487305;
	setAttr ".cel[129].ec" -type "float3" 0.46829915 0.46829915 0.46829915 ;
	setAttr ".cel[130].ep" 0.80070644617080688;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.82596480846405029;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.82981586456298828;
	setAttr ".cel[132].ec" -type "float3" 0.54522544 0.54522544 0.54522544 ;
	setAttr ".cel[133].ep" 0.83126628398895264;
	setAttr ".cel[133].ec" -type "float3" 0.72696728 0.72696728 0.72696728 ;
	setAttr ".cel[134].ep" 0.83296680450439453;
	setAttr ".cel[134].ec" -type "float3" 0.46525905 0.46525905 0.46525905 ;
	setAttr ".cel[135].ep" 0.83711796998977661;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.85272890329360962;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.85547167062759399;
	setAttr ".cel[137].ec" -type "float3" 0.70645154 0.70645154 0.70645154 ;
	setAttr ".cel[138].ep" 0.85650467872619629;
	setAttr ".cel[138].ec" -type "float3" 0.94193536 0.94193536 0.94193536 ;
	setAttr ".cel[139].ep" 0.85771578550338745;
	setAttr ".cel[139].ec" -type "float3" 0.60283864 0.60283864 0.60283864 ;
	setAttr ".cel[140].ep" 0.86067229509353638;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 0.88796317577362061;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[142].ep" 0.89235991239547729;
	setAttr ".cel[142].ec" -type "float3" 0.62557381 0.62557381 0.62557381 ;
	setAttr ".cel[143].ep" 0.8940158486366272;
	setAttr ".cel[143].ec" -type "float3" 0.8340984 0.8340984 0.8340984 ;
	setAttr ".cel[144].ep" 0.89595723152160645;
	setAttr ".cel[144].ec" -type "float3" 0.53382295 0.53382295 0.53382295 ;
	setAttr ".cel[145].ep" 0.90069657564163208;
	setAttr ".cel[145].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[146].ep" 0.91874659061431885;
	setAttr ".cel[146].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[147].ep" 0.92273461818695068;
	setAttr ".cel[147].ec" -type "float3" 0.54404014 0.54404014 0.54404014 ;
	setAttr ".cel[148].ep" 0.92423665523529053;
	setAttr ".cel[148].ec" -type "float3" 0.72538686 0.72538686 0.72538686 ;
	setAttr ".cel[149].ep" 0.92599761486053467;
	setAttr ".cel[149].ec" -type "float3" 0.46424758 0.46424758 0.46424758 ;
	setAttr ".cel[150].ep" 0.93029642105102539;
	setAttr ".cel[150].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[151].ep" 0.94685947895050049;
	setAttr ".cel[151].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[152].ep" 0.94963866472244263;
	setAttr ".cel[152].ec" -type "float3" 0.54747349 0.54747349 0.54747349 ;
	setAttr ".cel[153].ep" 0.95068538188934326;
	setAttr ".cel[153].ec" -type "float3" 0.72996461 0.72996461 0.72996461 ;
	setAttr ".cel[154].ep" 0.951912522315979;
	setAttr ".cel[154].ec" -type "float3" 0.46717736 0.46717736 0.46717736 ;
	setAttr ".cel[155].ep" 0.95490825176239014;
	setAttr ".cel[155].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[156].ep" 0.98084038496017456;
	setAttr ".cel[156].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[157].ep" 0.98379921913146973;
	setAttr ".cel[157].ec" -type "float3" 0.61097842 0.61097842 0.61097842 ;
	setAttr ".cel[158].ep" 0.98491364717483521;
	setAttr ".cel[158].ec" -type "float3" 0.8146379 0.8146379 0.8146379 ;
	setAttr ".cel[159].ep" 0.98622012138366699;
	setAttr ".cel[159].ec" -type "float3" 0.52136827 0.52136827 0.52136827 ;
	setAttr ".cel[160].ep" 0.98940956592559814;
	setAttr ".cel[160].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[161].ep" 1;
	setAttr ".cel[161].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialSmallDigitPlateCornerCut";
	rename -uid "3CA50A58-264B-0C9A-6860-ECB0A465D7BF";
createNode plusMinusAverage -n "MaterialSmallDigitPlateRising";
	rename -uid "9E3695E2-7C42-AF2C-162C-F7BB974338A9";
	setAttr -s 2 ".i1[1]"  -0.495;
createNode multDL -n "MaterialSmallDigitPlateRising0";
	rename -uid "FFCB28EC-F449-B79F-C5FA-12BA9A8FD7F8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSmallDigitPlateShoulder";
	rename -uid "0B215901-1E46-65D4-5C6F-CC943AA0ED81";
createNode plusMinusAverage -n "MaterialSmallDigitPlateShape";
	rename -uid "B9755990-F048-BEC9-CF1F-068C13BE0ACA";
	setAttr -s 5 ".i1[4]"  -0.064000003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSmallDigitPlateShape0";
	rename -uid "3CA0571A-A84D-9938-4A44-CEA51EF3CF50";
	setAttr ".i2" 23.1;
createNode multDL -n "MaterialSmallDigitPlateShape1";
	rename -uid "F9EC61E4-8840-5BDB-63C9-66973F83859B";
	setAttr ".i2" 4.43;
createNode multDL -n "MaterialSmallDigitPlateShape2";
	rename -uid "7576F0AD-EB4E-1DF2-0560-60A9E9167C33";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialSmallDigitPlateShape3";
	rename -uid "E86444DB-8B4C-30DC-9E98-6591CC79C758";
	setAttr ".i2" 0.031;
createNode plusMinusAverage -n "MaterialSmallDigitPlatePerimeterHalf";
	rename -uid "A6A39118-5644-A28C-4519-3D8FAE760EBC";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialSmallDigitPlatePerimeterHalf0";
	rename -uid "00EAA82C-B641-A2B0-4173-13AC3F3ADB18";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialSmallDigitPlatePerimeterLimit";
	rename -uid "A2F5EE8F-D741-97B1-1693-E39EFCF6F0D8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlatePerimeter";
	rename -uid "6E8DA1D6-AC4B-7D2B-65C6-B8802535300E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.49399998784065247;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.50599998235702515;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSmallDigitPlateEndBedLimit";
	rename -uid "004F8CE5-9447-EF84-2812-DEA6C83DCF11";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlateEndBed";
	rename -uid "16F53069-524A-D8A0-37E9-9180CCFE3142";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.82200002670288086;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.83399999141693115;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSmallDigitPlateOccupiedLimit";
	rename -uid "E638F70B-6B46-91C0-3A94-F59103A20C5E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlateOccupied";
	rename -uid "F5490D25-8C4B-9283-D6F4-BAA643CC187A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.93000000715255737;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialSmallDigitPlatePaleMoonX";
	rename -uid "3E7D8349-5340-0F2B-EFF8-62BC4228919F";
	setAttr -s 3 ".i1[2]"  -1.12489927;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitPlatePaleMoonX0";
	rename -uid "FA29F442-E94F-7D2F-3AA0-2EACD8FF5D98";
	setAttr ".i2" 2.4252527456356381;
createNode multDL -n "MaterialSmallDigitPlatePaleMoonX1";
	rename -uid "888478C7-D449-F767-BBD8-34AA1A82A02E";
	setAttr ".i2" -0.19513120274661536;
createNode plusMinusAverage -n "MaterialSmallDigitPlatePaleMoonY";
	rename -uid "769DC597-9B40-DF66-796B-91887DADD8B0";
	setAttr -s 3 ".i1[2]"  -0.40946323;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitPlatePaleMoonY0";
	rename -uid "032448E1-AF47-DDE8-794E-AB853C6254C6";
	setAttr ".i2" 0.51082117406916494;
createNode multDL -n "MaterialSmallDigitPlatePaleMoonY1";
	rename -uid "0C6FEA79-E647-96C3-E7BA-49BD0DEAE8BF";
	setAttr ".i2" 6.3489100538614469;
createNode multDL -n "MaterialSmallDigitPlatePaleMoonUU";
	rename -uid "2BF78396-FB4B-A957-0801-ABBC67877B80";
createNode multDL -n "MaterialSmallDigitPlatePaleMoonVV";
	rename -uid "5A758878-8740-3942-37C4-95B1AB8F3654";
createNode plusMinusAverage -n "MaterialSmallDigitPlatePaleMoonRadius";
	rename -uid "A2AF795B-A744-A93B-DFDE-E79803C2862E";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSmallDigitPlatePaleMoonRadius0";
	rename -uid "4C34E6CD-B34D-DE60-BD99-93AD6CB85884";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSmallDigitPlatePaleMoonRadius1";
	rename -uid "D013E91C-CC42-27E8-B0B9-9EBB1DBA5E01";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSmallDigitPlateLunulaHalf";
	rename -uid "BBB816AE-5A4A-2632-C8FB-8C8B79DD298C";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialSmallDigitPlateLunulaHalf0";
	rename -uid "F73B5945-0C40-BD3E-5A7F-C1B388540CDF";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialSmallDigitPlateLunulaLimit";
	rename -uid "A4C28D95-4C4B-8B1C-0EE7-0E803181E72B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlateLunula";
	rename -uid "EE383EE5-2845-CC60-6397-21964CEF1785";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.55849999189376831;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSmallDigitPlateJoinLimit";
	rename -uid "0282C3AA-DE4C-0FB7-EB20-41897C30F54B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlateJoin";
	rename -uid "BE3B1F68-D040-2A5B-3AF8-0897B0680F72";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.76800000667572021;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.82800000905990601;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.87300002574920654;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialSmallDigitPlateClipped";
	rename -uid "867B0183-6940-A6B7-9A8C-BEACD252F215";
createNode plusMinusAverage -n "MaterialSmallDigitPlateMilk";
	rename -uid "0E527BB7-BF4D-35F2-2812-86A997A64435";
	setAttr -s 5 ".i1[4]"  0.27000001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSmallDigitPlateMilk0";
	rename -uid "53A297B4-8843-7EF0-3D6D-26B25AB96584";
	setAttr ".i2" 0.181;
createNode multDL -n "MaterialSmallDigitPlateMilk1";
	rename -uid "4B275639-3C46-62DC-A35B-2AB59679E8F9";
	setAttr ".i2" 0.31;
createNode multDL -n "MaterialSmallDigitPlateMilk2";
	rename -uid "DD9D13CF-CE49-31A2-1A35-D1B165A6DAD8";
	setAttr ".i2" 0.193;
createNode multDL -n "MaterialSmallDigitPlateMilk3";
	rename -uid "44C33953-B648-FA8D-E0BF-59A9C92F7BA4";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "MaterialSmallDigitPlateArc";
	rename -uid "52E6BEC5-114D-0C95-0EE0-019DA70F4C17";
	setAttr -s 5 ".i1[4]"  0.50999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSmallDigitPlateArc0";
	rename -uid "3C669E60-E341-C360-06A9-BA9FB2D5A881";
	setAttr ".i2" -1.62;
createNode multDL -n "MaterialSmallDigitPlateArc1";
	rename -uid "37B7E43B-004B-6F9F-F0D5-839C56C5D5D1";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialSmallDigitPlateArc2";
	rename -uid "06825490-434B-AD9B-CCC6-13AD005AF742";
	setAttr ".i2" 0.174;
createNode multDL -n "MaterialSmallDigitPlateArc3";
	rename -uid "166809D8-1840-2A83-121F-FF99D7FAF8F0";
	setAttr ".i2" -0.34;
createNode plusMinusAverage -n "MaterialSmallDigitPlatePolished";
	rename -uid "8742D75E-274E-BCAC-0350-388C8DBC31BE";
	setAttr -s 5 ".i1[4]"  0.63200003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSmallDigitPlatePolished0";
	rename -uid "E1BD15A6-AE45-B89E-6448-D4910394CF22";
	setAttr ".i2" -0.318;
createNode multDL -n "MaterialSmallDigitPlatePolished1";
	rename -uid "4A3F3348-1547-1EA2-7260-E78C2FA329E7";
	setAttr ".i2" -0.346;
createNode multDL -n "MaterialSmallDigitPlatePolished2";
	rename -uid "473ACF6C-4D47-2762-64D9-3F9E1E145F3F";
	setAttr ".i2" 0.198;
createNode multDL -n "MaterialSmallDigitPlatePolished3";
	rename -uid "865407EE-7D47-66D8-3582-B0AD4C0F26D5";
	setAttr ".i2" 0.104;
createNode clamp -n "MaterialSmallDigitPlateColourInputLimit";
	rename -uid "BFA56BBF-854A-C183-6A3E-A49EB7FAA0D7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSmallDigitPlateReliefInputLimit";
	rename -uid "2DE86754-0A4C-213C-923F-53BE427A4DB2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSmallDigitPlateFinishInputLimit";
	rename -uid "D41E4CDD-524B-E822-6106-F2B4FE255004";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSmallDigitPlateBody";
	rename -uid "D7C4A556-2E4A-9D2A-E516-9ABD10D94137";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.43965718 0.31854677 0.22696587 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.52711511 0.37626213 0.26225066 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.79129791 0.61720657 0.47932017 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.88792312 0.79129791 0.69387174 ;
createNode ramp -n "MaterialSmallDigitPlateFinish";
	rename -uid "1CF9B09E-934C-4012-46CB-19A6BBFA057D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.551 0.551 0.551 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.37450001 0.37450001 0.37450001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.198 0.198 0.198 ;
createNode ramp -n "MaterialSmallDigitPlateFieldSection";
	rename -uid "B51329FC-594E-51E1-632F-05A685490830";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSmallDigitPlate";
	rename -uid "769BDF5F-7140-88A2-2A92-3E903FF1D4B0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 0.94000000000000006 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.3699999999999999 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0196 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 5.712 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 0.483 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.077 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.37000000476837158;
	setAttr ".transmission" 0.70499998331069946;
	setAttr ".transmission_depth" 0.0407;
	setAttr ".subsurface" 0.13300000131130219;
	setAttr ".subsurface_scale" 0.031;
	setAttr ".coat" 0.050999999046325684;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"NailUnit\", \"cm\": [0.9400000000000001, 1.3699999999999999, 0.0196], \"componentUuid\": \"5e6103d8-4225-5be1-90a0-913b0bdb6d70\", \"composition\": \"Nail bed and translucent plate viewed from above\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0196, \"digest\": \"a17da418f2ca3f7dad3df209446a838e5561ead0c7162bd314e20f8c6c6a6635\", \"domain\": \"surfaceHeight\", \"evidence\": \"The nail sits on a longitudinally ridged bed. The distal portion of the matrix shows through the plate. The nail bed and hard translucent plate share a local frame. The opaque support ends before the plate. Transfer properties and thicknesses are authored. The rest-space preview is not a combined lit rendering.\", \"family\": \"Nail unit\", \"fineMm\": 0.077, \"finish\": \"Translucent horn with a lightly worn lip\", \"heightCm\": 1.3699999999999999, \"high\": 0.551, \"ior\": 1.518, \"key\": \"SmallDigitPlate\", \"largeMm\": 5.712, \"layerUuid\": \"0f274ddb-6672-542f-935a-bc91cc01af10\", \"liquid\": false, \"low\": 0.198, \"midMm\": 0.483, \"name\": \"little fingernail, keratin plate\", \"objectUuid\": \"0ba6d3ea-df3c-5f3b-977e-f41ec4f20d7e\", \"offset\": 0.466, \"opacity\": 1.0, \"orientation\": \"+U across the nail. +V runs towards the free edge. +N faces out from the bed.\", \"placement\": \"Distal little fingernail\", \"placementRules\": {\"opposite\": null, \"phase\": \"resting\", \"pores\": \"unresolved\", \"position\": [0.466, 0.027, 0.411, 0.157], \"profile\": {\"bearing\": -4.6, \"count\": 32, \"solidTransmission\": {\"amount\": 0.705, \"referenceMm\": 0.407}, \"tip\": 0.828, \"warp\": 0.094}, \"seat\": \"68376e1b-d3d9-51f1-98a9-eacfb9c2f630\", \"side\": 1, \"support\": null}, \"process\": \"study_skin_plate\", \"runs\": 32, \"settings\": {\"anisotropy\": 0.37, \"coat\": 0.051, \"subsurface\": 0.133, \"subsurfaceMm\": 0.31}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/5-1-layers-of-the-skin\", \"https://dermnetnz.org/cme/principles/examination-of-the-nails\", \"https://www.ncbi.nlm.nih.gov/sites/books/NBK534769/?report=printable\", \"https://dermnetnz.org/cme/principles/structure-of-the-epidermis\"], \"structure\": \"Longitudinal fluting, arch and unsupported free edge\", \"tones\": [\"b19983\", \"c0a58c\", \"e6ceb8\", \"f2e6d9\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"20db1810-37e9-5ea4-8e7d-933d153330aa\", \"warpFraction\": 0.094, \"widthCm\": 0.9400000000000001}");
createNode bump2d -n "MaterialSmallDigitPlateImpression";
	rename -uid "844E69D3-8748-F2C8-5B61-4AA150B8DB0C";
	setAttr ".bd" 0.019600000232458115;
createNode shadingEngine -n "MaterialSmallDigitPlateCasting";
	rename -uid "870CEBB1-104F-D24C-B5F9-FCAB46189127";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "820B12F7-3848-28D4-C4F2-1EA17BBE7227";
createNode polyCube -n "polyCube4";
	rename -uid "29A16265-7F4B-3260-3802-2C84F68CD1C5";
	setAttr ".w" 0.94000000000000006;
	setAttr ".h" 0.2068;
	setAttr ".d" 1.3699999999999999;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel4";
	rename -uid "B8A4AF80-624B-CD59-4A06-2488B5991A92";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSmallDigitPlateRead";
	rename -uid "1C10C623-884B-E6B9-0D6A-8DBB8B998073";
createNode ramp -n "MaterialToeDigitBedBreadth";
	rename -uid "3CBD3565-BD44-F86B-8A6E-63B7B5664766";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialToeDigitBedBreadthFrame";
	rename -uid "06A0BF45-D846-19DE-84FE-9AA6D574E082";
createNode ramp -n "MaterialToeDigitBedLength";
	rename -uid "A0305DF8-6B49-46DB-E52F-DBB513352349";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialToeDigitBedLengthFrame";
	rename -uid "9D62FAD0-1E40-678F-A7C7-00B503F1AEE1";
createNode noise -n "MaterialToeDigitBedVascular";
	rename -uid "8F37A82E-D742-D233-7D6A-A1943E9B5815";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialToeDigitBedVascularMatrix";
	rename -uid "753FD4FB-1140-B2B4-BB3A-6388F4630DED";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.10612488 0.071975708 ;
	setAttr ".r" -6.32;
createNode noise -n "MaterialToeDigitBedBasalMelanin";
	rename -uid "2C08A28E-D74F-7EED-DC93-DBA49E78642C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.86000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialToeDigitBedBasalMelaninMatrix";
	rename -uid "E42361A6-4340-779B-DD90-4AB301470869";
	setAttr ".re" -type "float2" 11 8 ;
	setAttr ".of" -type "float2" 0.71955872 0.8344574 ;
createNode noise -n "MaterialToeDigitBedDriftTension";
	rename -uid "D2A073CA-C543-CBC9-5CAB-9ABD6CBE96AC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialToeDigitBedDriftTensionMatrix";
	rename -uid "235467CB-5443-20D5-AB9C-ADAD232A8434";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.30082703 0.84188843 ;
	setAttr ".r" -6.32;
createNode noise -n "MaterialToeDigitBedCorneum";
	rename -uid "0127A704-DA4B-E0B4-4848-E39AF04339CF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialToeDigitBedCorneumMatrix";
	rename -uid "F7A192B4-CA46-63DE-EF9A-1896DDEBECB6";
	setAttr ".re" -type "float2" 92 65 ;
	setAttr ".of" -type "float2" 0.43057251 0.60910034 ;
createNode noise -n "MaterialToeDigitBedLay";
	rename -uid "57FE1F1D-C341-CF23-26DA-259CDF924196";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 20;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialToeDigitBedLayMatrix";
	rename -uid "FCC46932-884E-A9F6-BDA9-239D1C697482";
	setAttr ".re" -type "float2" 5 2 ;
	setAttr ".of" -type "float2" 0.98991394 0.81954956 ;
	setAttr ".r" 7.68;
createNode plusMinusAverage -n "MaterialToeDigitBedArch";
	rename -uid "1350DE6F-B744-AEA7-A16C-5094FF8B5F0E";
	setAttr -s 2 ".i1[1]"  -0.5;
createNode multDL -n "MaterialToeDigitBedArch0";
	rename -uid "97483E2D-FE4B-92E3-24BF-9C8CCBE333E7";
	setAttr ".i2" 1;
createNode multDL -n "MaterialToeDigitBedArchCurve";
	rename -uid "375731FE-8B41-02C4-3BBF-28879E6C4AF8";
createNode plusMinusAverage -n "MaterialToeDigitBedDistal";
	rename -uid "FFA765F1-A249-AC4A-CFFD-D4BABDCA9154";
	setAttr -s 4 ".i1[3]"  0;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialToeDigitBedDistal0";
	rename -uid "179491C7-4E48-12B2-C7C6-91AD771AC831";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialToeDigitBedDistal1";
	rename -uid "41BF782F-9546-FC3B-9347-EC8202223CEF";
	setAttr ".i2" 0.512;
createNode multDL -n "MaterialToeDigitBedDistal2";
	rename -uid "589AF818-DD4A-B13B-9680-5AB682108935";
	setAttr ".i2" 0.066;
createNode plusMinusAverage -n "MaterialToeDigitBedPlateGrowth";
	rename -uid "6C2ADA02-C84C-4A00-180C-BCA944C5C80B";
	setAttr -s 4 ".i1[3]"  0.026000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialToeDigitBedPlateGrowth0";
	rename -uid "15592ED7-4341-2998-28C6-49BF92CD8AA1";
	setAttr ".i2" 0.926;
createNode multDL -n "MaterialToeDigitBedPlateGrowth1";
	rename -uid "385E1FBE-2840-F765-291C-6381CCC40E13";
	setAttr ".i2" 0.043;
createNode multDL -n "MaterialToeDigitBedPlateGrowth2";
	rename -uid "E6736880-1B4F-FDD2-8327-A7AA3CAB1FC8";
	setAttr ".i2" 0.009;
createNode clamp -n "MaterialToeDigitBedLongFlutesLimit";
	rename -uid "FD5F809F-3D4B-BD6B-DEC4-3FA45B16F696";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedLongFlutes";
	rename -uid "39F96246-5B4D-05BC-4F93-4FAC7F46C91F";
	setAttr ".in" 2;
	setAttr -s 117 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.019961530342698097;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.025322198867797852;
	setAttr ".cel[2].ec" -type "float3" 0.64270329 0.64270329 0.64270329 ;
	setAttr ".cel[3].ep" 0.027341153472661972;
	setAttr ".cel[3].ec" -type "float3" 0.85693777 0.85693777 0.85693777 ;
	setAttr ".cel[4].ep" 0.029708202928304672;
	setAttr ".cel[4].ec" -type "float3" 0.54844016 0.54844016 0.54844016 ;
	setAttr ".cel[5].ep" 0.035486586391925812;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.055934712290763855;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.059878598898649216;
	setAttr ".cel[7].ec" -type "float3" 0.70584816 0.70584816 0.70584816 ;
	setAttr ".cel[8].ep" 0.061363961547613144;
	setAttr ".cel[8].ec" -type "float3" 0.94113088 0.94113088 0.94113088 ;
	setAttr ".cel[9].ep" 0.063105419278144836;
	setAttr ".cel[9].ec" -type "float3" 0.60232377 0.60232377 0.60232377 ;
	setAttr ".cel[10].ep" 0.067356623709201813;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.09962790459394455;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.10552304238080978;
	setAttr ".cel[12].ec" -type "float3" 0.66321284 0.66321284 0.66321284 ;
	setAttr ".cel[13].ep" 0.10774329304695129;
	setAttr ".cel[13].ec" -type "float3" 0.88428378 0.88428378 0.88428378 ;
	setAttr ".cel[14].ep" 0.11034633964300156;
	setAttr ".cel[14].ec" -type "float3" 0.56594163 0.56594163 0.56594163 ;
	setAttr ".cel[15].ep" 0.11670083552598953;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.14856904745101929;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.15344186127185822;
	setAttr ".cel[17].ec" -type "float3" 0.51881492 0.51881492 0.51881492 ;
	setAttr ".cel[18].ep" 0.1552770733833313;
	setAttr ".cel[18].ec" -type "float3" 0.69175321 0.69175321 0.69175321 ;
	setAttr ".cel[19].ep" 0.15742871165275574;
	setAttr ".cel[19].ec" -type "float3" 0.44272205 0.44272205 0.44272205 ;
	setAttr ".cel[20].ep" 0.1626812219619751;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.19107961654663086;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.19557610154151917;
	setAttr ".cel[22].ec" -type "float3" 0.58953094 0.58953094 0.58953094 ;
	setAttr ".cel[23].ep" 0.19726957380771637;
	setAttr ".cel[23].ec" -type "float3" 0.78604126 0.78604126 0.78604126 ;
	setAttr ".cel[24].ep" 0.19925503432750702;
	setAttr ".cel[24].ec" -type "float3" 0.50306636 0.50306636 0.50306636 ;
	setAttr ".cel[25].ep" 0.20410189032554626;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.23465302586555481;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.23904173076152802;
	setAttr ".cel[27].ec" -type "float3" 0.68027985 0.68027985 0.68027985 ;
	setAttr ".cel[28].ep" 0.24069462716579437;
	setAttr ".cel[28].ec" -type "float3" 0.90703982 0.90703982 0.90703982 ;
	setAttr ".cel[29].ep" 0.24263250827789307;
	setAttr ".cel[29].ec" -type "float3" 0.58050549 0.58050549 0.58050549 ;
	setAttr ".cel[30].ep" 0.24736319482326508;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.27442452311515808;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.28055322170257568;
	setAttr ".cel[32].ec" -type "float3" 0.63769871 0.63769871 0.63769871 ;
	setAttr ".cel[33].ep" 0.28286144137382507;
	setAttr ".cel[33].ec" -type "float3" 0.85026497 0.85026497 0.85026497 ;
	setAttr ".cel[34].ep" 0.28556761145591736;
	setAttr ".cel[34].ec" -type "float3" 0.5441696 0.5441696 0.5441696 ;
	setAttr ".cel[35].ep" 0.29217386245727539;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.32110178470611572;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.32700455188751221;
	setAttr ".cel[37].ec" -type "float3" 0.53156191 0.53156191 0.53156191 ;
	setAttr ".cel[38].ep" 0.32922765612602234;
	setAttr ".cel[38].ec" -type "float3" 0.70874923 0.70874923 0.70874923 ;
	setAttr ".cel[39].ep" 0.33183407783508301;
	setAttr ".cel[39].ec" -type "float3" 0.45359951 0.45359951 0.45359951 ;
	setAttr ".cel[40].ep" 0.33819675445556641;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.36600485444068909;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.37080284953117371;
	setAttr ".cel[42].ec" -type "float3" 0.54061735 0.54061735 0.54061735 ;
	setAttr ".cel[43].ep" 0.37260991334915161;
	setAttr ".cel[43].ec" -type "float3" 0.72082317 0.72082317 0.72082317 ;
	setAttr ".cel[44].ep" 0.3747285008430481;
	setAttr ".cel[44].ec" -type "float3" 0.46132684 0.46132684 0.46132684 ;
	setAttr ".cel[45].ep" 0.37990036606788635;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.40505149960517883;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.40918737649917603;
	setAttr ".cel[47].ec" -type "float3" 0.58878535 0.58878535 0.58878535 ;
	setAttr ".cel[48].ep" 0.4107450544834137;
	setAttr ".cel[48].ec" -type "float3" 0.78504711 0.78504711 0.78504711 ;
	setAttr ".cel[49].ep" 0.41257131099700928;
	setAttr ".cel[49].ec" -type "float3" 0.50243014 0.50243014 0.50243014 ;
	setAttr ".cel[50].ep" 0.41702947020530701;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.44617915153503418;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.45004767179489136;
	setAttr ".cel[52].ec" -type "float3" 0.62945658 0.62945658 0.62945658 ;
	setAttr ".cel[53].ep" 0.45150464773178101;
	setAttr ".cel[53].ec" -type "float3" 0.83927548 0.83927548 0.83927548 ;
	setAttr ".cel[54].ep" 0.45321282744407654;
	setAttr ".cel[54].ec" -type "float3" 0.53713632 0.53713632 0.53713632 ;
	setAttr ".cel[55].ep" 0.45738276839256287;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.49598506093025208;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.5004919171333313;
	setAttr ".cel[57].ec" -type "float3" 0.7258715 0.7258715 0.7258715 ;
	setAttr ".cel[58].ep" 0.5021892786026001;
	setAttr ".cel[58].ec" -type "float3" 0.96782863 0.96782863 0.96782863 ;
	setAttr ".cel[59].ep" 0.50417929887771606;
	setAttr ".cel[59].ec" -type "float3" 0.61941034 0.61941034 0.61941034 ;
	setAttr ".cel[60].ep" 0.5090373158454895;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.54065549373626709;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.54553830623626709;
	setAttr ".cel[62].ec" -type "float3" 0.57570601 0.57570601 0.57570601 ;
	setAttr ".cel[63].ep" 0.54737728834152222;
	setAttr ".cel[63].ec" -type "float3" 0.76760799 0.76760799 0.76760799 ;
	setAttr ".cel[64].ep" 0.54953330755233765;
	setAttr ".cel[64].ec" -type "float3" 0.49126914 0.49126914 0.49126914 ;
	setAttr ".cel[65].ep" 0.55479657649993896;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.58162862062454224;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.58801215887069702;
	setAttr ".cel[67].ec" -type "float3" 0.71442389 0.71442389 0.71442389 ;
	setAttr ".cel[68].ep" 0.5904163122177124;
	setAttr ".cel[68].ec" -type "float3" 0.95256519 0.95256519 0.95256519 ;
	setAttr ".cel[69].ep" 0.59323501586914062;
	setAttr ".cel[69].ec" -type "float3" 0.60964173 0.60964173 0.60964173 ;
	setAttr ".cel[70].ep" 0.60011595487594604;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.62513995170593262;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.63002622127532959;
	setAttr ".cel[72].ec" -type "float3" 0.72233194 0.72233194 0.72233194 ;
	setAttr ".cel[73].ep" 0.63186651468276978;
	setAttr ".cel[73].ec" -type "float3" 0.96310925 0.96310925 0.96310925 ;
	setAttr ".cel[74].ep" 0.63402408361434937;
	setAttr ".cel[74].ec" -type "float3" 0.61638993 0.61638993 0.61638993 ;
	setAttr ".cel[75].ep" 0.63929110765457153;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.66655021905899048;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.6723288893699646;
	setAttr ".cel[77].ec" -type "float3" 0.72495717 0.72495717 0.72495717 ;
	setAttr ".cel[78].ep" 0.67450529336929321;
	setAttr ".cel[78].ec" -type "float3" 0.9666096 0.9666096 0.9666096 ;
	setAttr ".cel[79].ep" 0.67705690860748291;
	setAttr ".cel[79].ec" -type "float3" 0.61863011 0.61863011 0.61863011 ;
	setAttr ".cel[80].ep" 0.68328583240509033;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.71363973617553711;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.71872353553771973;
	setAttr ".cel[82].ec" -type "float3" 0.58701712 0.58701712 0.58701712 ;
	setAttr ".cel[83].ep" 0.7206382155418396;
	setAttr ".cel[83].ec" -type "float3" 0.78268951 0.78268951 0.78268951 ;
	setAttr ".cel[84].ep" 0.72288304567337036;
	setAttr ".cel[84].ec" -type "float3" 0.50092131 0.50092131 0.50092131 ;
	setAttr ".cel[85].ep" 0.72836297750473022;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.75239509344100952;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.75819939374923706;
	setAttr ".cel[87].ec" -type "float3" 0.70805395 0.70805395 0.70805395 ;
	setAttr ".cel[88].ep" 0.76038545370101929;
	setAttr ".cel[88].ec" -type "float3" 0.94407189 0.94407189 0.94407189 ;
	setAttr ".cel[89].ep" 0.76294839382171631;
	setAttr ".cel[89].ec" -type "float3" 0.60420603 0.60420603 0.60420603 ;
	setAttr ".cel[90].ep" 0.76920497417449951;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.79931867122650146;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.80583524703979492;
	setAttr ".cel[92].ec" -type "float3" 0.51815224 0.51815224 0.51815224 ;
	setAttr ".cel[93].ep" 0.80828952789306641;
	setAttr ".cel[93].ec" -type "float3" 0.69086969 0.69086969 0.69086969 ;
	setAttr ".cel[94].ep" 0.81116694211959839;
	setAttr ".cel[94].ec" -type "float3" 0.44215658 0.44215658 0.44215658 ;
	setAttr ".cel[95].ep" 0.8181912899017334;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.83665895462036133;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.84115844964981079;
	setAttr ".cel[97].ec" -type "float3" 0.60152125 0.60152125 0.60152125 ;
	setAttr ".cel[98].ep" 0.84285306930541992;
	setAttr ".cel[98].ec" -type "float3" 0.80202836 0.80202836 0.80202836 ;
	setAttr ".cel[99].ep" 0.84483987092971802;
	setAttr ".cel[99].ec" -type "float3" 0.51329815 0.51329815 0.51329815 ;
	setAttr ".cel[100].ep" 0.84968996047973633;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.88036054372787476;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.88594794273376465;
	setAttr ".cel[102].ec" -type "float3" 0.70510697 0.70510697 0.70510697 ;
	setAttr ".cel[103].ep" 0.88805228471755981;
	setAttr ".cel[103].ec" -type "float3" 0.94014263 0.94014263 0.94014263 ;
	setAttr ".cel[104].ep" 0.89051944017410278;
	setAttr ".cel[104].ec" -type "float3" 0.60169131 0.60169131 0.60169131 ;
	setAttr ".cel[105].ep" 0.8965422511100769;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.92340230941772461;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.92955505847930908;
	setAttr ".cel[107].ec" -type "float3" 0.64830929 0.64830929 0.64830929 ;
	setAttr ".cel[108].ep" 0.93187230825424194;
	setAttr ".cel[108].ec" -type "float3" 0.86441243 0.86441243 0.86441243 ;
	setAttr ".cel[109].ep" 0.93458908796310425;
	setAttr ".cel[109].ec" -type "float3" 0.55322391 0.55322391 0.55322391 ;
	setAttr ".cel[110].ep" 0.94122129678726196;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.97133892774581909;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.97751975059509277;
	setAttr ".cel[112].ec" -type "float3" 0.62543344 0.62543344 0.62543344 ;
	setAttr ".cel[113].ep" 0.97984755039215088;
	setAttr ".cel[113].ec" -type "float3" 0.83391124 0.83391124 0.83391124 ;
	setAttr ".cel[114].ep" 0.98257678747177124;
	setAttr ".cel[114].ec" -type "float3" 0.53370321 0.53370321 0.53370321 ;
	setAttr ".cel[115].ep" 0.98923921585083008;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 1;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialToeDigitBedCornerCut";
	rename -uid "AF8317E1-A045-5FDB-FD55-EA80188C195C";
createNode plusMinusAverage -n "MaterialToeDigitBedRising";
	rename -uid "F6CF14B9-1449-8822-7675-A597F6395D14";
	setAttr -s 2 ".i1[1]"  -0.495;
createNode multDL -n "MaterialToeDigitBedRising0";
	rename -uid "B2B5C1A2-A744-FDAC-E053-D8B9767EFD54";
	setAttr ".i2" 1;
createNode multDL -n "MaterialToeDigitBedShoulder";
	rename -uid "E7922AC8-C04A-B574-FC19-EE9D685044C5";
createNode plusMinusAverage -n "MaterialToeDigitBedShape";
	rename -uid "16E458D8-BB4D-F589-F049-CD91B4F3B1C7";
	setAttr -s 5 ".i1[4]"  -0.064000003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialToeDigitBedShape0";
	rename -uid "B8108507-6D4C-6E33-F80E-11A9F3C6B823";
	setAttr ".i2" 23.1;
createNode multDL -n "MaterialToeDigitBedShape1";
	rename -uid "421ADF63-F64F-0E9C-1864-FEA6D786A60C";
	setAttr ".i2" 4.43;
createNode multDL -n "MaterialToeDigitBedShape2";
	rename -uid "8D26A29D-CF4C-61AE-B5E9-4588C5BF2C57";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialToeDigitBedShape3";
	rename -uid "12856423-3D48-E15E-4E94-DF8FA9386326";
	setAttr ".i2" 0.031;
createNode plusMinusAverage -n "MaterialToeDigitBedPerimeterHalf";
	rename -uid "4B4B427B-5746-E30F-2120-BAA9757C0924";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialToeDigitBedPerimeterHalf0";
	rename -uid "583D729F-C74C-1D90-E295-DCA186360F03";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialToeDigitBedPerimeterLimit";
	rename -uid "AC2A4C79-F944-6318-FC04-6ABA2628C9C5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedPerimeter";
	rename -uid "0EA2651D-534F-4A3D-6830-2C9F6E52D421";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.49399998784065247;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.50599998235702515;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialToeDigitBedEndBedLimit";
	rename -uid "308D9CE0-2946-E7EF-C1FD-A5891B003311";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedEndBed";
	rename -uid "201EB3FA-214B-022C-F2A0-77B65F18C019";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.77399998903274536;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.78600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode multDL -n "MaterialToeDigitBedBedEnd";
	rename -uid "5DD93D36-A443-2678-FA05-0AA36597ECCB";
createNode clamp -n "MaterialToeDigitBedOccupiedLimit";
	rename -uid "83CE007B-444A-2516-61D4-FAB2189EAD32";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedOccupied";
	rename -uid "CE7F9C4D-5344-330D-A8A9-838FBE0D245E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.93000000715255737;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialToeDigitBedPaleMoonX";
	rename -uid "0DDFDFBE-1A4B-BF76-5BCF-94A1203946A1";
	setAttr -s 3 ".i1[2]"  -1.070082664;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitBedPaleMoonX0";
	rename -uid "E33FFF69-6D46-CA0F-892F-82914685355D";
	setAttr ".i2" 2.4124334718441141;
createNode multDL -n "MaterialToeDigitBedPaleMoonX1";
	rename -uid "BAAAE519-AF42-E8A1-A687-93B693A284E8";
	setAttr ".i2" -0.26718752967180115;
createNode plusMinusAverage -n "MaterialToeDigitBedPaleMoonY";
	rename -uid "DF4460BB-284F-AA4D-A18C-529F4E1F6433";
	setAttr -s 3 ".i1[2]"  -0.41237643;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitBedPaleMoonY0";
	rename -uid "C699C620-3E4B-B951-6209-5EA44DAE4C14";
	setAttr ".i2" 0.50963547326287995;
createNode multDL -n "MaterialToeDigitBedPaleMoonY1";
	rename -uid "6FFE8A94-8D43-7914-0C06-4392293C7BF1";
	setAttr ".i2" 4.601493474073032;
createNode multDL -n "MaterialToeDigitBedPaleMoonUU";
	rename -uid "2B4F323A-FD4C-9033-E8EA-EC9B508C4854";
createNode multDL -n "MaterialToeDigitBedPaleMoonVV";
	rename -uid "1FD48042-AE43-5A07-6700-CD9703DFA6B1";
createNode plusMinusAverage -n "MaterialToeDigitBedPaleMoonRadius";
	rename -uid "C8862720-1B47-4AB0-D05A-6C9FA351063A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitBedPaleMoonRadius0";
	rename -uid "BCABE108-7E4C-C7C8-62E5-51899B865720";
	setAttr ".i2" 1;
createNode multDL -n "MaterialToeDigitBedPaleMoonRadius1";
	rename -uid "E010C94B-A740-8D64-1333-679C67E14DB4";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialToeDigitBedLunulaHalf";
	rename -uid "3CDD26D5-BD4B-BB10-AA70-44BAF5D54D10";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialToeDigitBedLunulaHalf0";
	rename -uid "59ED23B6-CB47-A9A5-2CA4-24BEC900C8AD";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialToeDigitBedLunulaLimit";
	rename -uid "E75AEE48-244D-54A1-100E-53B1F0A21B67";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedLunula";
	rename -uid "2E47E12B-4B45-ED4E-30C5-699B6C995412";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.55849999189376831;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialToeDigitBedJoinLimit";
	rename -uid "9E5F53FE-134F-8606-7F3D-01B6C94006A1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedJoin";
	rename -uid "E4FD40FF-9B43-392B-F168-36A05D2D648B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.72000002861022949;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.77999997138977051;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.82499998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode noise -n "MaterialToeDigitBedNarrowPink";
	rename -uid "33DAD99E-4449-91F1-5F42-2D9C18CD22B9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.88999998569488525;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialToeDigitBedNarrowPinkMatrix";
	rename -uid "EC13396C-754E-16C9-3597-29A0627BAEF2";
	setAttr ".re" -type "float2" 8 1 ;
	setAttr ".of" -type "float2" 0.22026062 0.68069458 ;
createNode plusMinusAverage -n "MaterialToeDigitBedDermalRed";
	rename -uid "CA44B372-7A4A-DC38-1B46-7E96115BE136";
	setAttr -s 6 ".i1[5]"  0.30199999;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialToeDigitBedDermalRed0";
	rename -uid "E18D53D9-954B-6B5C-4C40-4A85C184F3DF";
	setAttr ".i2" -0.324;
createNode multDL -n "MaterialToeDigitBedDermalRed1";
	rename -uid "F84FC2A0-174A-EBC1-CE20-98AA60A648C8";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialToeDigitBedDermalRed2";
	rename -uid "084D9D1E-B443-FD00-84A0-58A517C1E811";
	setAttr ".i2" 0.388;
createNode multDL -n "MaterialToeDigitBedDermalRed3";
	rename -uid "F8FEFBB2-134E-5FC2-8267-F88CBB9CEA9B";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialToeDigitBedDermalRed4";
	rename -uid "49D3EB76-FD42-C7D9-4919-6E85A2A0005A";
	setAttr ".i2" 0.22;
createNode plusMinusAverage -n "MaterialToeDigitBedSoftBed";
	rename -uid "0F769F03-F747-A1CE-B41A-7E94191B82AE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialToeDigitBedSoftBed0";
	rename -uid "DCD07834-C94B-0CEB-2B04-39AB2D91BB4E";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialToeDigitBedSoftBed1";
	rename -uid "F48EBF6B-4C46-999D-986E-3C931DA9D19A";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialToeDigitBedSoftBed2";
	rename -uid "6A5084E9-0B4A-8E5A-418A-0D89FB823963";
	setAttr ".i2" 0.36;
createNode plusMinusAverage -n "MaterialToeDigitBedNap";
	rename -uid "EB2C3B86-3A44-9066-4E57-8ABA3272C9AF";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitBedNap0";
	rename -uid "AD2FA93D-8645-ED6E-9AE2-98A1B2F5A33B";
	setAttr ".i2" 0.77;
createNode multDL -n "MaterialToeDigitBedNap1";
	rename -uid "7475512B-4A4C-C2E3-2205-588FD433F565";
	setAttr ".i2" 0.23;
createNode clamp -n "MaterialToeDigitBedColourInputLimit";
	rename -uid "8B175552-9A4A-B334-90D7-989D8980B4E4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialToeDigitBedReliefInputLimit";
	rename -uid "7314F23C-9545-E490-B2CF-88AE6D5D99AB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialToeDigitBedFinishInputLimit";
	rename -uid "2BDDA93D-3949-853E-3347-61AFE2303CEE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitBedBody";
	rename -uid "D4288CD8-0346-A29E-5ED7-74A3E6179EB2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.054480277 0.017641954 0.014443844 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.19806932 0.056128491 0.045186203 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.41254261 0.14126329 0.093058966 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.59061885 0.2663556 0.13843161 ;
createNode ramp -n "MaterialToeDigitBedFinish";
	rename -uid "BE1F236A-A440-19D9-F6D0-A183538C34BC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode ramp -n "MaterialToeDigitBedFieldSection";
	rename -uid "62DEEAD3-9C46-D3B6-8140-D098484ACE85";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialToeDigitBed";
	rename -uid "87D23375-2149-F653-A765-64857A02438D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.13 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.8539999999999999 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.018 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 8.245 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.37 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.116 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.3990000486373901;
	setAttr ".specular_anisotropy" 0.14499999582767487;
	setAttr ".subsurface" 0.42199999094009399;
	setAttr ".subsurface_scale" 0.083;
	setAttr ".coat" 0.027000000700354576;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"NailUnit\", \"cm\": [2.13, 1.8539999999999999, 0.018], \"componentUuid\": \"bacff680-e0eb-5cc6-8320-42290dfdd4ba\", \"composition\": \"Nail bed and translucent plate viewed from above\", \"coverageMode\": \"cutout\", \"depthCm\": 0.018, \"digest\": \"21ee1303db77317d79b8214a42e1f0909ecf3984e8dacd9a421fe8c6586452f7\", \"domain\": \"surfaceHeight\", \"evidence\": \"The nail sits on a longitudinally ridged bed. The distal portion of the matrix shows through the plate. The nail bed and hard translucent plate share a local frame. The opaque support ends before the plate. Transfer properties and thicknesses are authored. The rest-space preview is not a combined lit rendering.\", \"family\": \"Nail unit\", \"fineMm\": 0.116, \"finish\": \"Pigment ends at the attached margin\", \"heightCm\": 1.8539999999999999, \"high\": 0.58, \"ior\": 1.399, \"key\": \"ToeDigitBed\", \"largeMm\": 8.245, \"layerUuid\": \"8dc190c5-700b-5bf0-a632-1a5823770b9f\", \"liquid\": false, \"low\": 0.27, \"midMm\": 1.37, \"name\": \"large toenail, soft nail bed\", \"objectUuid\": \"a999aeae-4d7b-55ab-a706-b0111aa2d811\", \"offset\": 0.448, \"opacity\": 1.0, \"orientation\": \"+U across the nail. +V runs towards the free edge. +N faces out from the bed.\", \"placement\": \"Distal large toenail\", \"placementRules\": {\"opposite\": null, \"phase\": \"resting\", \"pores\": \"unresolved\", \"position\": [0.448, 0.04, 0.412, 0.216], \"profile\": {\"bearing\": -6.32, \"count\": 23, \"tip\": 0.78, \"warp\": 0.094}, \"seat\": \"d972094c-5e24-5706-8139-a9ed14a57b12\", \"side\": 1, \"support\": null}, \"process\": \"study_skin_bed\", \"runs\": 23, \"settings\": {\"anisotropy\": 0.145, \"coat\": 0.027, \"subsurface\": 0.422, \"subsurfaceMm\": 0.83}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/5-1-layers-of-the-skin\", \"https://dermnetnz.org/cme/principles/examination-of-the-nails\", \"https://www.ncbi.nlm.nih.gov/sites/books/NBK534769/?report=printable\", \"https://dermnetnz.org/cme/principles/structure-of-the-epidermis\"], \"structure\": \"Pale proximal lunula crossing the longitudinal ridges\", \"tones\": [\"422420\", \"7b433c\", \"ac6956\", \"ca8d68\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"ec5b5fba-290b-534a-ab5f-7dc0cc63fa4b\", \"warpFraction\": 0.094, \"widthCm\": 2.13}");
createNode bump2d -n "MaterialToeDigitBedImpression";
	rename -uid "07414BBA-D74D-B65D-5216-D98CA0062822";
	setAttr ".bd" 0.017999999225139618;
createNode shadingEngine -n "MaterialToeDigitBedCasting";
	rename -uid "84674470-1844-DE2D-CE00-978BE1AEE761";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "A7A95443-3A49-BFB5-DB1A-12988D30BBEE";
createNode polyCube -n "polyCube5";
	rename -uid "D5314CC2-DC45-01C2-6626-7AAD43132580";
	setAttr ".w" 2.13;
	setAttr ".h" 0.40787999999999996;
	setAttr ".d" 1.8539999999999999;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel5";
	rename -uid "B51A3B63-AD40-7BBB-01A7-B3A8B660BF17";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialToeDigitBedRead";
	rename -uid "6E2C970E-D241-4FFB-B8AA-A5B950270527";
createNode ramp -n "MaterialToeDigitPlateBreadth";
	rename -uid "875AC357-BE49-6187-7730-2CBB2A8798EF";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialToeDigitPlateBreadthFrame";
	rename -uid "B3CE2DB6-544F-AB47-A8CB-8291908FA58A";
createNode ramp -n "MaterialToeDigitPlateLength";
	rename -uid "D8D0C864-0043-DFB3-0FC4-79BE3C24BF8F";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialToeDigitPlateLengthFrame";
	rename -uid "F1F50603-9B43-9F0D-59D0-3D9C66BE80B5";
createNode noise -n "MaterialToeDigitPlateVascular";
	rename -uid "AE694374-AB46-EC81-93E5-D4BA11843BD2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialToeDigitPlateVascularMatrix";
	rename -uid "CA509A12-A742-9FC5-E92F-67A9CEC6E4EC";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.10612488 0.071975708 ;
	setAttr ".r" -6.32;
createNode noise -n "MaterialToeDigitPlateBasalMelanin";
	rename -uid "14443DB0-A34B-58A9-4D64-1E836F2AAED2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.86000001430511475;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialToeDigitPlateBasalMelaninMatrix";
	rename -uid "1E7BA33C-0442-1639-F8BA-9AA610796DA5";
	setAttr ".re" -type "float2" 11 8 ;
	setAttr ".of" -type "float2" 0.71955872 0.8344574 ;
createNode noise -n "MaterialToeDigitPlateDriftTension";
	rename -uid "B5E3B7C5-7748-C719-372F-138A916E0D3E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialToeDigitPlateDriftTensionMatrix";
	rename -uid "D973967C-8B48-2193-A4EE-FDB35E1882EA";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.30082703 0.84188843 ;
	setAttr ".r" -6.32;
createNode noise -n "MaterialToeDigitPlateCorneum";
	rename -uid "3D864662-8F44-6EF7-C666-C384CC28CBEA";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialToeDigitPlateCorneumMatrix";
	rename -uid "64049139-1247-3FF5-0804-BAB801C2A4C0";
	setAttr ".re" -type "float2" 92 65 ;
	setAttr ".of" -type "float2" 0.43057251 0.60910034 ;
createNode noise -n "MaterialToeDigitPlateLay";
	rename -uid "80A7CD9E-DC4D-F014-AA7D-7897623C0ACE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 20;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialToeDigitPlateLayMatrix";
	rename -uid "CC9B1D4F-5946-51F4-B0ED-39AB64E1DFFC";
	setAttr ".re" -type "float2" 5 2 ;
	setAttr ".of" -type "float2" 0.98991394 0.81954956 ;
	setAttr ".r" 7.68;
createNode plusMinusAverage -n "MaterialToeDigitPlateArch";
	rename -uid "3BF7B150-1A49-4FDE-D95D-0F9A4DEBABAD";
	setAttr -s 2 ".i1[1]"  -0.5;
createNode multDL -n "MaterialToeDigitPlateArch0";
	rename -uid "34EF3259-094F-8569-A3C1-E587A7880A9B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialToeDigitPlateArchCurve";
	rename -uid "25C36096-D941-AA74-0BAA-64984E4D4C97";
createNode plusMinusAverage -n "MaterialToeDigitPlateDistal";
	rename -uid "F70280AE-2E4E-04AB-4049-9EBC2D914681";
	setAttr -s 4 ".i1[3]"  0;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialToeDigitPlateDistal0";
	rename -uid "EE19F965-F14C-7D11-9582-44A185C60253";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialToeDigitPlateDistal1";
	rename -uid "4C5CA853-8C4B-F286-D48D-1FA81DB0BE13";
	setAttr ".i2" 0.512;
createNode multDL -n "MaterialToeDigitPlateDistal2";
	rename -uid "8CD5BB00-1549-77B7-07B5-1EBA620C01DC";
	setAttr ".i2" 0.066;
createNode plusMinusAverage -n "MaterialToeDigitPlatePlateGrowth";
	rename -uid "2F5670C0-7D43-0FAD-BCCA-1F8FA9B4ED3C";
	setAttr -s 4 ".i1[3]"  0.026000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialToeDigitPlatePlateGrowth0";
	rename -uid "EC8D5827-834C-D5C8-CB90-59910EB26B2C";
	setAttr ".i2" 0.926;
createNode multDL -n "MaterialToeDigitPlatePlateGrowth1";
	rename -uid "B327BC26-614C-9C2A-B77B-F09D18D95B0F";
	setAttr ".i2" 0.043;
createNode multDL -n "MaterialToeDigitPlatePlateGrowth2";
	rename -uid "06639150-5E48-B384-DA96-A6B22DCCA23F";
	setAttr ".i2" 0.009;
createNode clamp -n "MaterialToeDigitPlateLongFlutesLimit";
	rename -uid "213179F8-2046-135A-3560-9592BD2851F4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlateLongFlutes";
	rename -uid "659F7CD6-3D4E-3FEC-A059-99ACD5D9B2BA";
	setAttr ".in" 2;
	setAttr -s 117 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.019961530342698097;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.025322198867797852;
	setAttr ".cel[2].ec" -type "float3" 0.64270329 0.64270329 0.64270329 ;
	setAttr ".cel[3].ep" 0.027341153472661972;
	setAttr ".cel[3].ec" -type "float3" 0.85693777 0.85693777 0.85693777 ;
	setAttr ".cel[4].ep" 0.029708202928304672;
	setAttr ".cel[4].ec" -type "float3" 0.54844016 0.54844016 0.54844016 ;
	setAttr ".cel[5].ep" 0.035486586391925812;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.055934712290763855;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.059878598898649216;
	setAttr ".cel[7].ec" -type "float3" 0.70584816 0.70584816 0.70584816 ;
	setAttr ".cel[8].ep" 0.061363961547613144;
	setAttr ".cel[8].ec" -type "float3" 0.94113088 0.94113088 0.94113088 ;
	setAttr ".cel[9].ep" 0.063105419278144836;
	setAttr ".cel[9].ec" -type "float3" 0.60232377 0.60232377 0.60232377 ;
	setAttr ".cel[10].ep" 0.067356623709201813;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.09962790459394455;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.10552304238080978;
	setAttr ".cel[12].ec" -type "float3" 0.66321284 0.66321284 0.66321284 ;
	setAttr ".cel[13].ep" 0.10774329304695129;
	setAttr ".cel[13].ec" -type "float3" 0.88428378 0.88428378 0.88428378 ;
	setAttr ".cel[14].ep" 0.11034633964300156;
	setAttr ".cel[14].ec" -type "float3" 0.56594163 0.56594163 0.56594163 ;
	setAttr ".cel[15].ep" 0.11670083552598953;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.14856904745101929;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.15344186127185822;
	setAttr ".cel[17].ec" -type "float3" 0.51881492 0.51881492 0.51881492 ;
	setAttr ".cel[18].ep" 0.1552770733833313;
	setAttr ".cel[18].ec" -type "float3" 0.69175321 0.69175321 0.69175321 ;
	setAttr ".cel[19].ep" 0.15742871165275574;
	setAttr ".cel[19].ec" -type "float3" 0.44272205 0.44272205 0.44272205 ;
	setAttr ".cel[20].ep" 0.1626812219619751;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.19107961654663086;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.19557610154151917;
	setAttr ".cel[22].ec" -type "float3" 0.58953094 0.58953094 0.58953094 ;
	setAttr ".cel[23].ep" 0.19726957380771637;
	setAttr ".cel[23].ec" -type "float3" 0.78604126 0.78604126 0.78604126 ;
	setAttr ".cel[24].ep" 0.19925503432750702;
	setAttr ".cel[24].ec" -type "float3" 0.50306636 0.50306636 0.50306636 ;
	setAttr ".cel[25].ep" 0.20410189032554626;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.23465302586555481;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.23904173076152802;
	setAttr ".cel[27].ec" -type "float3" 0.68027985 0.68027985 0.68027985 ;
	setAttr ".cel[28].ep" 0.24069462716579437;
	setAttr ".cel[28].ec" -type "float3" 0.90703982 0.90703982 0.90703982 ;
	setAttr ".cel[29].ep" 0.24263250827789307;
	setAttr ".cel[29].ec" -type "float3" 0.58050549 0.58050549 0.58050549 ;
	setAttr ".cel[30].ep" 0.24736319482326508;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.27442452311515808;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.28055322170257568;
	setAttr ".cel[32].ec" -type "float3" 0.63769871 0.63769871 0.63769871 ;
	setAttr ".cel[33].ep" 0.28286144137382507;
	setAttr ".cel[33].ec" -type "float3" 0.85026497 0.85026497 0.85026497 ;
	setAttr ".cel[34].ep" 0.28556761145591736;
	setAttr ".cel[34].ec" -type "float3" 0.5441696 0.5441696 0.5441696 ;
	setAttr ".cel[35].ep" 0.29217386245727539;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.32110178470611572;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.32700455188751221;
	setAttr ".cel[37].ec" -type "float3" 0.53156191 0.53156191 0.53156191 ;
	setAttr ".cel[38].ep" 0.32922765612602234;
	setAttr ".cel[38].ec" -type "float3" 0.70874923 0.70874923 0.70874923 ;
	setAttr ".cel[39].ep" 0.33183407783508301;
	setAttr ".cel[39].ec" -type "float3" 0.45359951 0.45359951 0.45359951 ;
	setAttr ".cel[40].ep" 0.33819675445556641;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.36600485444068909;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.37080284953117371;
	setAttr ".cel[42].ec" -type "float3" 0.54061735 0.54061735 0.54061735 ;
	setAttr ".cel[43].ep" 0.37260991334915161;
	setAttr ".cel[43].ec" -type "float3" 0.72082317 0.72082317 0.72082317 ;
	setAttr ".cel[44].ep" 0.3747285008430481;
	setAttr ".cel[44].ec" -type "float3" 0.46132684 0.46132684 0.46132684 ;
	setAttr ".cel[45].ep" 0.37990036606788635;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.40505149960517883;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.40918737649917603;
	setAttr ".cel[47].ec" -type "float3" 0.58878535 0.58878535 0.58878535 ;
	setAttr ".cel[48].ep" 0.4107450544834137;
	setAttr ".cel[48].ec" -type "float3" 0.78504711 0.78504711 0.78504711 ;
	setAttr ".cel[49].ep" 0.41257131099700928;
	setAttr ".cel[49].ec" -type "float3" 0.50243014 0.50243014 0.50243014 ;
	setAttr ".cel[50].ep" 0.41702947020530701;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.44617915153503418;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.45004767179489136;
	setAttr ".cel[52].ec" -type "float3" 0.62945658 0.62945658 0.62945658 ;
	setAttr ".cel[53].ep" 0.45150464773178101;
	setAttr ".cel[53].ec" -type "float3" 0.83927548 0.83927548 0.83927548 ;
	setAttr ".cel[54].ep" 0.45321282744407654;
	setAttr ".cel[54].ec" -type "float3" 0.53713632 0.53713632 0.53713632 ;
	setAttr ".cel[55].ep" 0.45738276839256287;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.49598506093025208;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.5004919171333313;
	setAttr ".cel[57].ec" -type "float3" 0.7258715 0.7258715 0.7258715 ;
	setAttr ".cel[58].ep" 0.5021892786026001;
	setAttr ".cel[58].ec" -type "float3" 0.96782863 0.96782863 0.96782863 ;
	setAttr ".cel[59].ep" 0.50417929887771606;
	setAttr ".cel[59].ec" -type "float3" 0.61941034 0.61941034 0.61941034 ;
	setAttr ".cel[60].ep" 0.5090373158454895;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.54065549373626709;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.54553830623626709;
	setAttr ".cel[62].ec" -type "float3" 0.57570601 0.57570601 0.57570601 ;
	setAttr ".cel[63].ep" 0.54737728834152222;
	setAttr ".cel[63].ec" -type "float3" 0.76760799 0.76760799 0.76760799 ;
	setAttr ".cel[64].ep" 0.54953330755233765;
	setAttr ".cel[64].ec" -type "float3" 0.49126914 0.49126914 0.49126914 ;
	setAttr ".cel[65].ep" 0.55479657649993896;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.58162862062454224;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.58801215887069702;
	setAttr ".cel[67].ec" -type "float3" 0.71442389 0.71442389 0.71442389 ;
	setAttr ".cel[68].ep" 0.5904163122177124;
	setAttr ".cel[68].ec" -type "float3" 0.95256519 0.95256519 0.95256519 ;
	setAttr ".cel[69].ep" 0.59323501586914062;
	setAttr ".cel[69].ec" -type "float3" 0.60964173 0.60964173 0.60964173 ;
	setAttr ".cel[70].ep" 0.60011595487594604;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.62513995170593262;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.63002622127532959;
	setAttr ".cel[72].ec" -type "float3" 0.72233194 0.72233194 0.72233194 ;
	setAttr ".cel[73].ep" 0.63186651468276978;
	setAttr ".cel[73].ec" -type "float3" 0.96310925 0.96310925 0.96310925 ;
	setAttr ".cel[74].ep" 0.63402408361434937;
	setAttr ".cel[74].ec" -type "float3" 0.61638993 0.61638993 0.61638993 ;
	setAttr ".cel[75].ep" 0.63929110765457153;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.66655021905899048;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.6723288893699646;
	setAttr ".cel[77].ec" -type "float3" 0.72495717 0.72495717 0.72495717 ;
	setAttr ".cel[78].ep" 0.67450529336929321;
	setAttr ".cel[78].ec" -type "float3" 0.9666096 0.9666096 0.9666096 ;
	setAttr ".cel[79].ep" 0.67705690860748291;
	setAttr ".cel[79].ec" -type "float3" 0.61863011 0.61863011 0.61863011 ;
	setAttr ".cel[80].ep" 0.68328583240509033;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.71363973617553711;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.71872353553771973;
	setAttr ".cel[82].ec" -type "float3" 0.58701712 0.58701712 0.58701712 ;
	setAttr ".cel[83].ep" 0.7206382155418396;
	setAttr ".cel[83].ec" -type "float3" 0.78268951 0.78268951 0.78268951 ;
	setAttr ".cel[84].ep" 0.72288304567337036;
	setAttr ".cel[84].ec" -type "float3" 0.50092131 0.50092131 0.50092131 ;
	setAttr ".cel[85].ep" 0.72836297750473022;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.75239509344100952;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.75819939374923706;
	setAttr ".cel[87].ec" -type "float3" 0.70805395 0.70805395 0.70805395 ;
	setAttr ".cel[88].ep" 0.76038545370101929;
	setAttr ".cel[88].ec" -type "float3" 0.94407189 0.94407189 0.94407189 ;
	setAttr ".cel[89].ep" 0.76294839382171631;
	setAttr ".cel[89].ec" -type "float3" 0.60420603 0.60420603 0.60420603 ;
	setAttr ".cel[90].ep" 0.76920497417449951;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.79931867122650146;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.80583524703979492;
	setAttr ".cel[92].ec" -type "float3" 0.51815224 0.51815224 0.51815224 ;
	setAttr ".cel[93].ep" 0.80828952789306641;
	setAttr ".cel[93].ec" -type "float3" 0.69086969 0.69086969 0.69086969 ;
	setAttr ".cel[94].ep" 0.81116694211959839;
	setAttr ".cel[94].ec" -type "float3" 0.44215658 0.44215658 0.44215658 ;
	setAttr ".cel[95].ep" 0.8181912899017334;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.83665895462036133;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.84115844964981079;
	setAttr ".cel[97].ec" -type "float3" 0.60152125 0.60152125 0.60152125 ;
	setAttr ".cel[98].ep" 0.84285306930541992;
	setAttr ".cel[98].ec" -type "float3" 0.80202836 0.80202836 0.80202836 ;
	setAttr ".cel[99].ep" 0.84483987092971802;
	setAttr ".cel[99].ec" -type "float3" 0.51329815 0.51329815 0.51329815 ;
	setAttr ".cel[100].ep" 0.84968996047973633;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.88036054372787476;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.88594794273376465;
	setAttr ".cel[102].ec" -type "float3" 0.70510697 0.70510697 0.70510697 ;
	setAttr ".cel[103].ep" 0.88805228471755981;
	setAttr ".cel[103].ec" -type "float3" 0.94014263 0.94014263 0.94014263 ;
	setAttr ".cel[104].ep" 0.89051944017410278;
	setAttr ".cel[104].ec" -type "float3" 0.60169131 0.60169131 0.60169131 ;
	setAttr ".cel[105].ep" 0.8965422511100769;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.92340230941772461;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.92955505847930908;
	setAttr ".cel[107].ec" -type "float3" 0.64830929 0.64830929 0.64830929 ;
	setAttr ".cel[108].ep" 0.93187230825424194;
	setAttr ".cel[108].ec" -type "float3" 0.86441243 0.86441243 0.86441243 ;
	setAttr ".cel[109].ep" 0.93458908796310425;
	setAttr ".cel[109].ec" -type "float3" 0.55322391 0.55322391 0.55322391 ;
	setAttr ".cel[110].ep" 0.94122129678726196;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.97133892774581909;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.97751975059509277;
	setAttr ".cel[112].ec" -type "float3" 0.62543344 0.62543344 0.62543344 ;
	setAttr ".cel[113].ep" 0.97984755039215088;
	setAttr ".cel[113].ec" -type "float3" 0.83391124 0.83391124 0.83391124 ;
	setAttr ".cel[114].ep" 0.98257678747177124;
	setAttr ".cel[114].ec" -type "float3" 0.53370321 0.53370321 0.53370321 ;
	setAttr ".cel[115].ep" 0.98923921585083008;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 1;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialToeDigitPlateCornerCut";
	rename -uid "87D36AA4-1D41-3B3F-0125-8699A554B4D8";
createNode plusMinusAverage -n "MaterialToeDigitPlateRising";
	rename -uid "DCBC1F84-8E4E-988F-CF8E-BAA92911BE38";
	setAttr -s 2 ".i1[1]"  -0.495;
createNode multDL -n "MaterialToeDigitPlateRising0";
	rename -uid "9C8EF1A3-844D-E331-2E23-EE9118A7D209";
	setAttr ".i2" 1;
createNode multDL -n "MaterialToeDigitPlateShoulder";
	rename -uid "0E01EBA5-EF4D-E886-7750-2E95AA014ECC";
createNode plusMinusAverage -n "MaterialToeDigitPlateShape";
	rename -uid "E5FAF546-5D46-9C26-F0C7-E69EA05ADFD6";
	setAttr -s 5 ".i1[4]"  -0.064000003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialToeDigitPlateShape0";
	rename -uid "3E1AAE1B-7341-BD1A-1E65-70815F10EA06";
	setAttr ".i2" 23.1;
createNode multDL -n "MaterialToeDigitPlateShape1";
	rename -uid "50E7C3AB-4144-3D7F-170B-1EBFE14D9ACE";
	setAttr ".i2" 4.43;
createNode multDL -n "MaterialToeDigitPlateShape2";
	rename -uid "C0292D64-6C4C-1D00-BD92-7FB8450B2AC0";
	setAttr ".i2" 0.069;
createNode multDL -n "MaterialToeDigitPlateShape3";
	rename -uid "4690E5C4-0146-21B4-EE54-5A9B4A9995A8";
	setAttr ".i2" 0.031;
createNode plusMinusAverage -n "MaterialToeDigitPlatePerimeterHalf";
	rename -uid "97B56D3C-3C44-D163-3315-159461469C8B";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialToeDigitPlatePerimeterHalf0";
	rename -uid "389CF966-604A-D276-0C7A-9B9F6579BA4C";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialToeDigitPlatePerimeterLimit";
	rename -uid "819C1FF4-DB40-2FB5-0808-51A2276702C1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlatePerimeter";
	rename -uid "100A1F1C-0942-9058-2FDF-D5989963C673";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.49399998784065247;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.50599998235702515;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialToeDigitPlateEndBedLimit";
	rename -uid "134050A3-A54E-6EB6-E59D-77BA6FBD521D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlateEndBed";
	rename -uid "C909B766-6642-81C4-5489-059EF324093E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.77399998903274536;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.78600001335144043;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialToeDigitPlateOccupiedLimit";
	rename -uid "8238214F-6A42-E2C2-3952-0B9BD45C5BEC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlateOccupied";
	rename -uid "71EB7520-F34B-8DD2-F4DB-F9AFE26C5CBD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.070000000298023224;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.93000000715255737;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialToeDigitPlatePaleMoonX";
	rename -uid "160FCA38-C94C-1252-960F-1782F3A9F050";
	setAttr -s 3 ".i1[2]"  -1.070082664;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitPlatePaleMoonX0";
	rename -uid "617FF124-B940-8457-1967-9B8CECC81081";
	setAttr ".i2" 2.4124334718441141;
createNode multDL -n "MaterialToeDigitPlatePaleMoonX1";
	rename -uid "89F6D7C9-2F45-1B48-7F3E-6A92FE9E3162";
	setAttr ".i2" -0.26718752967180115;
createNode plusMinusAverage -n "MaterialToeDigitPlatePaleMoonY";
	rename -uid "4942FDD3-2346-67AD-4A35-9DA5B61E341A";
	setAttr -s 3 ".i1[2]"  -0.41237643;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitPlatePaleMoonY0";
	rename -uid "A8F71855-334A-D4D6-427E-E2B15E9049A2";
	setAttr ".i2" 0.50963547326287995;
createNode multDL -n "MaterialToeDigitPlatePaleMoonY1";
	rename -uid "D714354C-D140-BF5A-F1D0-6D9945B76578";
	setAttr ".i2" 4.601493474073032;
createNode multDL -n "MaterialToeDigitPlatePaleMoonUU";
	rename -uid "05774DF6-BE48-7CEB-171D-21B76A44990B";
createNode multDL -n "MaterialToeDigitPlatePaleMoonVV";
	rename -uid "93CCE31E-CC48-37E8-F2FC-E59C05C20246";
createNode plusMinusAverage -n "MaterialToeDigitPlatePaleMoonRadius";
	rename -uid "C8A3D279-8A47-D38F-9C02-9FA20EB924F2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialToeDigitPlatePaleMoonRadius0";
	rename -uid "B5CB2F3B-E74A-F744-2F1A-19BA088508A5";
	setAttr ".i2" 1;
createNode multDL -n "MaterialToeDigitPlatePaleMoonRadius1";
	rename -uid "FE3F82BD-154F-B5AE-E54F-DF82E2472C75";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialToeDigitPlateLunulaHalf";
	rename -uid "E6EE219E-8048-2DA4-12BC-81A1A1E5F4A3";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialToeDigitPlateLunulaHalf0";
	rename -uid "77421122-0440-9A76-20D0-C89945252C2A";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialToeDigitPlateLunulaLimit";
	rename -uid "A27F5DB9-9C4B-A468-7A99-89B66F0AC1F4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlateLunula";
	rename -uid "CEF12AC6-DD4F-7FFF-8DF6-2A966C114B84";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.40999999642372131;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.55849999189376831;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialToeDigitPlateJoinLimit";
	rename -uid "496311FA-0247-FC80-F31E-B2A0E87B4714";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlateJoin";
	rename -uid "A0219F27-D249-67CC-A7A2-CDAA3BC265D9";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.72000002861022949;
	setAttr ".cel[1].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[2].ep" 0.77999997138977051;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
	setAttr ".cel[3].ep" 0.82499998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialToeDigitPlateClipped";
	rename -uid "91103297-B84E-323B-8519-4297F06A3EF8";
createNode plusMinusAverage -n "MaterialToeDigitPlateMilk";
	rename -uid "685AF338-CF4D-647A-83D7-FEA74AED7CEF";
	setAttr -s 5 ".i1[4]"  0.27000001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialToeDigitPlateMilk0";
	rename -uid "738A7B13-0D48-B04A-1FDA-09898B5C5E0A";
	setAttr ".i2" 0.181;
createNode multDL -n "MaterialToeDigitPlateMilk1";
	rename -uid "6D03FD29-B140-5048-77FC-C18A549675C6";
	setAttr ".i2" 0.31;
createNode multDL -n "MaterialToeDigitPlateMilk2";
	rename -uid "4F52F339-FC49-28B8-8FDA-05A07910F388";
	setAttr ".i2" 0.193;
createNode multDL -n "MaterialToeDigitPlateMilk3";
	rename -uid "9CD43689-184F-6898-A0C3-B1AEE18DE8B4";
	setAttr ".i2" 0.11;
createNode plusMinusAverage -n "MaterialToeDigitPlateArc";
	rename -uid "F49DDAEF-4147-EC32-D481-3AABE6D82BBE";
	setAttr -s 5 ".i1[4]"  0.50999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialToeDigitPlateArc0";
	rename -uid "87123B08-FA4D-EC78-2464-B4997EC569EE";
	setAttr ".i2" -1.62;
createNode multDL -n "MaterialToeDigitPlateArc1";
	rename -uid "BC15AAE5-BF4A-0633-CCD5-0ABD49E91A61";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialToeDigitPlateArc2";
	rename -uid "BD264EA6-0643-8736-C6AE-FBBF0EE5FB4D";
	setAttr ".i2" 0.174;
createNode multDL -n "MaterialToeDigitPlateArc3";
	rename -uid "B3756D47-4647-BD54-190D-51A51E65FAA4";
	setAttr ".i2" -0.34;
createNode plusMinusAverage -n "MaterialToeDigitPlatePolished";
	rename -uid "92B2D93E-FE41-2ED7-F912-8BBCEFA64BAC";
	setAttr -s 5 ".i1[4]"  0.63200003;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialToeDigitPlatePolished0";
	rename -uid "7B52D7DC-6E4A-3DFF-F38C-38A59C685CFA";
	setAttr ".i2" -0.318;
createNode multDL -n "MaterialToeDigitPlatePolished1";
	rename -uid "BB54E793-9049-15B3-6392-5CB0D66CD03D";
	setAttr ".i2" -0.346;
createNode multDL -n "MaterialToeDigitPlatePolished2";
	rename -uid "58E1D7D2-E94D-94E8-D544-929F49F9C548";
	setAttr ".i2" 0.198;
createNode multDL -n "MaterialToeDigitPlatePolished3";
	rename -uid "11E8E5DE-B34E-CDFF-05BC-C984F5E6457A";
	setAttr ".i2" 0.104;
createNode clamp -n "MaterialToeDigitPlateColourInputLimit";
	rename -uid "FA2B9F7B-5141-CFCA-B950-67A0E2EB81B0";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialToeDigitPlateReliefInputLimit";
	rename -uid "6D1A5E0D-A84A-897A-3CBC-9DBE858677FC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialToeDigitPlateFinishInputLimit";
	rename -uid "43609634-D74B-9E69-A001-EBABCDD25612";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialToeDigitPlateBody";
	rename -uid "C58F6D4E-2E43-995F-467B-B88AA98332BE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.31854677 0.17144111 0.099898726 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.43415365 0.23455058 0.11953843 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.67244315 0.51491767 0.27889428 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.91309863 0.74540418 0.56471151 ;
createNode ramp -n "MaterialToeDigitPlateFinish";
	rename -uid "2B6DECBD-7F4D-3A9B-B616-4DABCBAD84BD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.551 0.551 0.551 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.37450001 0.37450001 0.37450001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.198 0.198 0.198 ;
createNode ramp -n "MaterialToeDigitPlateFieldSection";
	rename -uid "A53F7FAC-8647-F405-454C-B5A00552B553";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialToeDigitPlate";
	rename -uid "B2BC626C-8C4B-2395-E4B9-FDA11D4F81EE";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.13 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 1.8539999999999999 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0196 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 8.245 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.37 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.116 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.5180000066757202;
	setAttr ".specular_anisotropy" 0.37000000476837158;
	setAttr ".transmission" 0.51399999856948853;
	setAttr ".transmission_depth" 0.084;
	setAttr ".subsurface" 0.13300000131130219;
	setAttr ".subsurface_scale" 0.031;
	setAttr ".coat" 0.050999999046325684;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"NailUnit\", \"cm\": [2.13, 1.8539999999999999, 0.0196], \"componentUuid\": \"bacff680-e0eb-5cc6-8320-42290dfdd4ba\", \"composition\": \"Nail bed and translucent plate viewed from above\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0196, \"digest\": \"0300bc4822bf64f3513e9b904af3096f146272a237faec7d809c54208a0346b8\", \"domain\": \"surfaceHeight\", \"evidence\": \"The nail sits on a longitudinally ridged bed. The distal portion of the matrix shows through the plate. The nail bed and hard translucent plate share a local frame. The opaque support ends before the plate. Transfer properties and thicknesses are authored. The rest-space preview is not a combined lit rendering.\", \"family\": \"Nail unit\", \"fineMm\": 0.116, \"finish\": \"Translucent horn with a lightly worn lip\", \"heightCm\": 1.8539999999999999, \"high\": 0.551, \"ior\": 1.518, \"key\": \"ToeDigitPlate\", \"largeMm\": 8.245, \"layerUuid\": \"d1bb4bd3-9cab-50fd-8a67-86c3497f242b\", \"liquid\": false, \"low\": 0.198, \"midMm\": 1.37, \"name\": \"large toenail, keratin plate\", \"objectUuid\": \"a999aeae-4d7b-55ab-a706-b0111aa2d811\", \"offset\": 0.448, \"opacity\": 1.0, \"orientation\": \"+U across the nail. +V runs towards the free edge. +N faces out from the bed.\", \"placement\": \"Distal large toenail\", \"placementRules\": {\"opposite\": null, \"phase\": \"resting\", \"pores\": \"unresolved\", \"position\": [0.448, 0.04, 0.412, 0.216], \"profile\": {\"bearing\": -6.32, \"count\": 23, \"solidTransmission\": {\"amount\": 0.514, \"referenceMm\": 0.84}, \"tip\": 0.78, \"warp\": 0.094}, \"seat\": \"d972094c-5e24-5706-8139-a9ed14a57b12\", \"side\": 1, \"support\": null}, \"process\": \"study_skin_plate\", \"runs\": 23, \"settings\": {\"anisotropy\": 0.37, \"coat\": 0.051, \"subsurface\": 0.133, \"subsurfaceMm\": 0.31}, \"sources\": [\"https://openstax.org/books/anatomy-and-physiology-2e/pages/5-1-layers-of-the-skin\", \"https://dermnetnz.org/cme/principles/examination-of-the-nails\", \"https://www.ncbi.nlm.nih.gov/sites/books/NBK534769/?report=printable\", \"https://dermnetnz.org/cme/principles/structure-of-the-epidermis\"], \"structure\": \"Longitudinal fluting, arch and unsupported free edge\", \"tones\": [\"997359\", \"b08561\", \"d6be90\", \"f5e0c6\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"be8c2327-7b33-5b9c-895b-b0667cb6d147\", \"warpFraction\": 0.094, \"widthCm\": 2.13}");
createNode bump2d -n "MaterialToeDigitPlateImpression";
	rename -uid "43C52D9A-2E4B-1CCB-0ACB-6D8B7B9E5CAA";
	setAttr ".bd" 0.019600000232458115;
createNode shadingEngine -n "MaterialToeDigitPlateCasting";
	rename -uid "CFC2D5CB-B94E-2D05-7C44-E0BA62EA3CC9";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "0E210382-134B-149F-A8ED-D68C82CE7633";
createNode polyCube -n "polyCube6";
	rename -uid "77808438-C540-B972-866B-229C54282461";
	setAttr ".w" 2.13;
	setAttr ".h" 0.40787999999999996;
	setAttr ".d" 1.8539999999999999;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel6";
	rename -uid "B9347E94-A640-CA2A-A371-59813B2F149C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialToeDigitPlateRead";
	rename -uid "7A117459-B446-5549-F23E-8987A073F2DC";
createNode script -n "uiConfigurationScriptNode";
	rename -uid "DF3FBA69-3840-0244-47A1-3A90FB78C781";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "BBB11038-0741-0085-A56A-739A73352EC3";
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
	setAttr -s 8 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 12 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 411 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 99 ".tx";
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
connectAttr "polyBevel1.out" "MaterialDigitBedCouponShape.i";
connectAttr "polyBevel2.out" "MaterialDigitPlateCouponShape.i";
connectAttr "polyBevel3.out" "MaterialSmallDigitBedCouponShape.i";
connectAttr "polyBevel4.out" "MaterialSmallDigitPlateCouponShape.i";
connectAttr "polyBevel5.out" "MaterialToeDigitBedCouponShape.i";
connectAttr "polyBevel6.out" "MaterialToeDigitPlateCouponShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialDigitBedCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialDigitPlateCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSmallDigitBedCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSmallDigitPlateCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialToeDigitBedCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialToeDigitPlateCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialDigitBedCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialDigitPlateCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSmallDigitBedCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSmallDigitPlateCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialToeDigitBedCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialToeDigitPlateCasting.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "MaterialDigitBedBreadthFrame.o" "MaterialDigitBedBreadth.uv";
connectAttr "MaterialDigitBedBreadthFrame.ofs" "MaterialDigitBedBreadth.fs";
connectAttr "MaterialDigitBedLengthFrame.o" "MaterialDigitBedLength.uv";
connectAttr "MaterialDigitBedLengthFrame.ofs" "MaterialDigitBedLength.fs";
connectAttr "MaterialDigitBedVascularMatrix.o" "MaterialDigitBedVascular.uv";
connectAttr "MaterialDigitBedVascularMatrix.ofs" "MaterialDigitBedVascular.fs";
connectAttr "MaterialDigitBedBasalMelaninMatrix.o" "MaterialDigitBedBasalMelanin.uv"
		;
connectAttr "MaterialDigitBedBasalMelaninMatrix.ofs" "MaterialDigitBedBasalMelanin.fs"
		;
connectAttr "MaterialDigitBedDriftTensionMatrix.o" "MaterialDigitBedDriftTension.uv"
		;
connectAttr "MaterialDigitBedDriftTensionMatrix.ofs" "MaterialDigitBedDriftTension.fs"
		;
connectAttr "MaterialDigitBedCorneumMatrix.o" "MaterialDigitBedCorneum.uv";
connectAttr "MaterialDigitBedCorneumMatrix.ofs" "MaterialDigitBedCorneum.fs";
connectAttr "MaterialDigitBedLayMatrix.o" "MaterialDigitBedLay.uv";
connectAttr "MaterialDigitBedLayMatrix.ofs" "MaterialDigitBedLay.fs";
connectAttr "MaterialDigitBedArch0.o" "MaterialDigitBedArch.i1[0]";
connectAttr "MaterialDigitBedBreadth.ocr" "MaterialDigitBedArch0.i1";
connectAttr "MaterialDigitBedArch.o1" "MaterialDigitBedArchCurve.i1";
connectAttr "MaterialDigitBedArch.o1" "MaterialDigitBedArchCurve.i2";
connectAttr "MaterialDigitBedDistal0.o" "MaterialDigitBedDistal.i1[0]";
connectAttr "MaterialDigitBedDistal1.o" "MaterialDigitBedDistal.i1[1]";
connectAttr "MaterialDigitBedDistal2.o" "MaterialDigitBedDistal.i1[2]";
connectAttr "MaterialDigitBedLength.ocr" "MaterialDigitBedDistal0.i1";
connectAttr "MaterialDigitBedArchCurve.o" "MaterialDigitBedDistal1.i1";
connectAttr "MaterialDigitBedDriftTension.ocr" "MaterialDigitBedDistal2.i1";
connectAttr "MaterialDigitBedPlateGrowth0.o" "MaterialDigitBedPlateGrowth.i1[0]"
		;
connectAttr "MaterialDigitBedPlateGrowth1.o" "MaterialDigitBedPlateGrowth.i1[1]"
		;
connectAttr "MaterialDigitBedPlateGrowth2.o" "MaterialDigitBedPlateGrowth.i1[2]"
		;
connectAttr "MaterialDigitBedBreadth.ocr" "MaterialDigitBedPlateGrowth0.i1";
connectAttr "MaterialDigitBedDriftTension.ocr" "MaterialDigitBedPlateGrowth1.i1"
		;
connectAttr "MaterialDigitBedBasalMelanin.ocr" "MaterialDigitBedPlateGrowth2.i1"
		;
connectAttr "MaterialDigitBedPlateGrowth.o1" "MaterialDigitBedLongFlutesLimit.ipr"
		;
connectAttr "MaterialDigitBedLongFlutesLimit.opr" "MaterialDigitBedLongFlutes.v"
		;
connectAttr "MaterialDigitBedArchCurve.o" "MaterialDigitBedCornerCut.i1";
connectAttr "MaterialDigitBedArchCurve.o" "MaterialDigitBedCornerCut.i2";
connectAttr "MaterialDigitBedRising0.o" "MaterialDigitBedRising.i1[0]";
connectAttr "MaterialDigitBedLength.ocr" "MaterialDigitBedRising0.i1";
connectAttr "MaterialDigitBedRising.o1" "MaterialDigitBedShoulder.i1";
connectAttr "MaterialDigitBedRising.o1" "MaterialDigitBedShoulder.i2";
connectAttr "MaterialDigitBedShape0.o" "MaterialDigitBedShape.i1[0]";
connectAttr "MaterialDigitBedShape1.o" "MaterialDigitBedShape.i1[1]";
connectAttr "MaterialDigitBedShape2.o" "MaterialDigitBedShape.i1[2]";
connectAttr "MaterialDigitBedShape3.o" "MaterialDigitBedShape.i1[3]";
connectAttr "MaterialDigitBedCornerCut.o" "MaterialDigitBedShape0.i1";
connectAttr "MaterialDigitBedShoulder.o" "MaterialDigitBedShape1.i1";
connectAttr "MaterialDigitBedBasalMelanin.ocr" "MaterialDigitBedShape2.i1";
connectAttr "MaterialDigitBedDriftTension.ocr" "MaterialDigitBedShape3.i1";
connectAttr "MaterialDigitBedPerimeterHalf0.o" "MaterialDigitBedPerimeterHalf.i1[0]"
		;
connectAttr "MaterialDigitBedShape.o1" "MaterialDigitBedPerimeterHalf0.i1";
connectAttr "MaterialDigitBedPerimeterHalf.o1" "MaterialDigitBedPerimeterLimit.ipr"
		;
connectAttr "MaterialDigitBedPerimeterLimit.opr" "MaterialDigitBedPerimeter.v";
connectAttr "MaterialDigitBedDistal.o1" "MaterialDigitBedEndBedLimit.ipr";
connectAttr "MaterialDigitBedEndBedLimit.opr" "MaterialDigitBedEndBed.v";
connectAttr "MaterialDigitBedPerimeter.ocr" "MaterialDigitBedBedEnd.i1";
connectAttr "MaterialDigitBedEndBed.ocr" "MaterialDigitBedBedEnd.i2";
connectAttr "MaterialDigitBedBedEnd.o" "MaterialDigitBedOccupiedLimit.ipr";
connectAttr "MaterialDigitBedOccupiedLimit.opr" "MaterialDigitBedOccupied.v";
connectAttr "MaterialDigitBedPaleMoonX0.o" "MaterialDigitBedPaleMoonX.i1[0]";
connectAttr "MaterialDigitBedPaleMoonX1.o" "MaterialDigitBedPaleMoonX.i1[1]";
connectAttr "MaterialDigitBedBreadth.ocr" "MaterialDigitBedPaleMoonX0.i1";
connectAttr "MaterialDigitBedLength.ocr" "MaterialDigitBedPaleMoonX1.i1";
connectAttr "MaterialDigitBedPaleMoonY0.o" "MaterialDigitBedPaleMoonY.i1[0]";
connectAttr "MaterialDigitBedPaleMoonY1.o" "MaterialDigitBedPaleMoonY.i1[1]";
connectAttr "MaterialDigitBedBreadth.ocr" "MaterialDigitBedPaleMoonY0.i1";
connectAttr "MaterialDigitBedLength.ocr" "MaterialDigitBedPaleMoonY1.i1";
connectAttr "MaterialDigitBedPaleMoonX.o1" "MaterialDigitBedPaleMoonUU.i1";
connectAttr "MaterialDigitBedPaleMoonX.o1" "MaterialDigitBedPaleMoonUU.i2";
connectAttr "MaterialDigitBedPaleMoonY.o1" "MaterialDigitBedPaleMoonVV.i1";
connectAttr "MaterialDigitBedPaleMoonY.o1" "MaterialDigitBedPaleMoonVV.i2";
connectAttr "MaterialDigitBedPaleMoonRadius0.o" "MaterialDigitBedPaleMoonRadius.i1[0]"
		;
connectAttr "MaterialDigitBedPaleMoonRadius1.o" "MaterialDigitBedPaleMoonRadius.i1[1]"
		;
connectAttr "MaterialDigitBedPaleMoonUU.o" "MaterialDigitBedPaleMoonRadius0.i1";
connectAttr "MaterialDigitBedPaleMoonVV.o" "MaterialDigitBedPaleMoonRadius1.i1";
connectAttr "MaterialDigitBedLunulaHalf0.o" "MaterialDigitBedLunulaHalf.i1[0]";
connectAttr "MaterialDigitBedPaleMoonRadius.o1" "MaterialDigitBedLunulaHalf0.i1"
		;
connectAttr "MaterialDigitBedLunulaHalf.o1" "MaterialDigitBedLunulaLimit.ipr";
connectAttr "MaterialDigitBedLunulaLimit.opr" "MaterialDigitBedLunula.v";
connectAttr "MaterialDigitBedDistal.o1" "MaterialDigitBedJoinLimit.ipr";
connectAttr "MaterialDigitBedJoinLimit.opr" "MaterialDigitBedJoin.v";
connectAttr "MaterialDigitBedNarrowPinkMatrix.o" "MaterialDigitBedNarrowPink.uv"
		;
connectAttr "MaterialDigitBedNarrowPinkMatrix.ofs" "MaterialDigitBedNarrowPink.fs"
		;
connectAttr "MaterialDigitBedDermalRed0.o" "MaterialDigitBedDermalRed.i1[0]";
connectAttr "MaterialDigitBedDermalRed1.o" "MaterialDigitBedDermalRed.i1[1]";
connectAttr "MaterialDigitBedDermalRed2.o" "MaterialDigitBedDermalRed.i1[2]";
connectAttr "MaterialDigitBedDermalRed3.o" "MaterialDigitBedDermalRed.i1[3]";
connectAttr "MaterialDigitBedDermalRed4.o" "MaterialDigitBedDermalRed.i1[4]";
connectAttr "MaterialDigitBedNarrowPink.ocr" "MaterialDigitBedDermalRed0.i1";
connectAttr "MaterialDigitBedVascular.ocr" "MaterialDigitBedDermalRed1.i1";
connectAttr "MaterialDigitBedLunula.ocr" "MaterialDigitBedDermalRed2.i1";
connectAttr "MaterialDigitBedLay.ocr" "MaterialDigitBedDermalRed3.i1";
connectAttr "MaterialDigitBedJoin.ocr" "MaterialDigitBedDermalRed4.i1";
connectAttr "MaterialDigitBedSoftBed0.o" "MaterialDigitBedSoftBed.i1[0]";
connectAttr "MaterialDigitBedSoftBed1.o" "MaterialDigitBedSoftBed.i1[1]";
connectAttr "MaterialDigitBedSoftBed2.o" "MaterialDigitBedSoftBed.i1[2]";
connectAttr "MaterialDigitBedLongFlutes.ocr" "MaterialDigitBedSoftBed0.i1";
connectAttr "MaterialDigitBedLay.ocr" "MaterialDigitBedSoftBed1.i1";
connectAttr "MaterialDigitBedVascular.ocr" "MaterialDigitBedSoftBed2.i1";
connectAttr "MaterialDigitBedNap0.o" "MaterialDigitBedNap.i1[0]";
connectAttr "MaterialDigitBedNap1.o" "MaterialDigitBedNap.i1[1]";
connectAttr "MaterialDigitBedNarrowPink.ocr" "MaterialDigitBedNap0.i1";
connectAttr "MaterialDigitBedCorneum.ocr" "MaterialDigitBedNap1.i1";
connectAttr "MaterialDigitBedDermalRed.o1" "MaterialDigitBedColourInputLimit.ipr"
		;
connectAttr "MaterialDigitBedSoftBed.o1" "MaterialDigitBedReliefInputLimit.ipr";
connectAttr "MaterialDigitBedNap.o1" "MaterialDigitBedFinishInputLimit.ipr";
connectAttr "MaterialDigitBedColourInputLimit.opr" "MaterialDigitBedBody.v";
connectAttr "MaterialDigitBedFinishInputLimit.opr" "MaterialDigitBedFinish.v";
connectAttr "MaterialDigitBedReliefInputLimit.opr" "MaterialDigitBedFieldSection.v"
		;
connectAttr "MaterialDigitBedBody.oc" "MaterialDigitBed.base_color";
connectAttr "MaterialDigitBedFinish.ocr" "MaterialDigitBed.specular_roughness";
connectAttr "MaterialDigitBedImpression.o" "MaterialDigitBed.n";
connectAttr "MaterialDigitBedBody.oc" "MaterialDigitBed.subsurface_color";
connectAttr "MaterialDigitBedOccupied.oc" "MaterialDigitBed.opacity";
connectAttr "MaterialDigitBedFieldSection.ocr" "MaterialDigitBedImpression.bv";
connectAttr "MaterialDigitBed.out" "MaterialDigitBedCasting.ss";
connectAttr "MaterialDigitBedCouponShape.iog" "MaterialDigitBedCasting.dsm" -na;
connectAttr "MaterialDigitBedCasting.msg" "materialInfo1.sg";
connectAttr "polyCube1.out" "polyBevel1.ip";
connectAttr "MaterialDigitBedCouponShape.wm" "polyBevel1.mp";
connectAttr "MaterialDigitBedFieldSection.ocr" "MaterialDigitBedRead.i1x";
connectAttr "MaterialDigitBedFinish.ocr" "MaterialDigitBedRead.i1y";
connectAttr "MaterialDigitBedOccupied.ocr" "MaterialDigitBedRead.i1z";
connectAttr "MaterialDigitPlateBreadthFrame.o" "MaterialDigitPlateBreadth.uv";
connectAttr "MaterialDigitPlateBreadthFrame.ofs" "MaterialDigitPlateBreadth.fs";
connectAttr "MaterialDigitPlateLengthFrame.o" "MaterialDigitPlateLength.uv";
connectAttr "MaterialDigitPlateLengthFrame.ofs" "MaterialDigitPlateLength.fs";
connectAttr "MaterialDigitPlateVascularMatrix.o" "MaterialDigitPlateVascular.uv"
		;
connectAttr "MaterialDigitPlateVascularMatrix.ofs" "MaterialDigitPlateVascular.fs"
		;
connectAttr "MaterialDigitPlateBasalMelaninMatrix.o" "MaterialDigitPlateBasalMelanin.uv"
		;
connectAttr "MaterialDigitPlateBasalMelaninMatrix.ofs" "MaterialDigitPlateBasalMelanin.fs"
		;
connectAttr "MaterialDigitPlateDriftTensionMatrix.o" "MaterialDigitPlateDriftTension.uv"
		;
connectAttr "MaterialDigitPlateDriftTensionMatrix.ofs" "MaterialDigitPlateDriftTension.fs"
		;
connectAttr "MaterialDigitPlateCorneumMatrix.o" "MaterialDigitPlateCorneum.uv";
connectAttr "MaterialDigitPlateCorneumMatrix.ofs" "MaterialDigitPlateCorneum.fs"
		;
connectAttr "MaterialDigitPlateLayMatrix.o" "MaterialDigitPlateLay.uv";
connectAttr "MaterialDigitPlateLayMatrix.ofs" "MaterialDigitPlateLay.fs";
connectAttr "MaterialDigitPlateArch0.o" "MaterialDigitPlateArch.i1[0]";
connectAttr "MaterialDigitPlateBreadth.ocr" "MaterialDigitPlateArch0.i1";
connectAttr "MaterialDigitPlateArch.o1" "MaterialDigitPlateArchCurve.i1";
connectAttr "MaterialDigitPlateArch.o1" "MaterialDigitPlateArchCurve.i2";
connectAttr "MaterialDigitPlateDistal0.o" "MaterialDigitPlateDistal.i1[0]";
connectAttr "MaterialDigitPlateDistal1.o" "MaterialDigitPlateDistal.i1[1]";
connectAttr "MaterialDigitPlateDistal2.o" "MaterialDigitPlateDistal.i1[2]";
connectAttr "MaterialDigitPlateLength.ocr" "MaterialDigitPlateDistal0.i1";
connectAttr "MaterialDigitPlateArchCurve.o" "MaterialDigitPlateDistal1.i1";
connectAttr "MaterialDigitPlateDriftTension.ocr" "MaterialDigitPlateDistal2.i1";
connectAttr "MaterialDigitPlatePlateGrowth0.o" "MaterialDigitPlatePlateGrowth.i1[0]"
		;
connectAttr "MaterialDigitPlatePlateGrowth1.o" "MaterialDigitPlatePlateGrowth.i1[1]"
		;
connectAttr "MaterialDigitPlatePlateGrowth2.o" "MaterialDigitPlatePlateGrowth.i1[2]"
		;
connectAttr "MaterialDigitPlateBreadth.ocr" "MaterialDigitPlatePlateGrowth0.i1";
connectAttr "MaterialDigitPlateDriftTension.ocr" "MaterialDigitPlatePlateGrowth1.i1"
		;
connectAttr "MaterialDigitPlateBasalMelanin.ocr" "MaterialDigitPlatePlateGrowth2.i1"
		;
connectAttr "MaterialDigitPlatePlateGrowth.o1" "MaterialDigitPlateLongFlutesLimit.ipr"
		;
connectAttr "MaterialDigitPlateLongFlutesLimit.opr" "MaterialDigitPlateLongFlutes.v"
		;
connectAttr "MaterialDigitPlateArchCurve.o" "MaterialDigitPlateCornerCut.i1";
connectAttr "MaterialDigitPlateArchCurve.o" "MaterialDigitPlateCornerCut.i2";
connectAttr "MaterialDigitPlateRising0.o" "MaterialDigitPlateRising.i1[0]";
connectAttr "MaterialDigitPlateLength.ocr" "MaterialDigitPlateRising0.i1";
connectAttr "MaterialDigitPlateRising.o1" "MaterialDigitPlateShoulder.i1";
connectAttr "MaterialDigitPlateRising.o1" "MaterialDigitPlateShoulder.i2";
connectAttr "MaterialDigitPlateShape0.o" "MaterialDigitPlateShape.i1[0]";
connectAttr "MaterialDigitPlateShape1.o" "MaterialDigitPlateShape.i1[1]";
connectAttr "MaterialDigitPlateShape2.o" "MaterialDigitPlateShape.i1[2]";
connectAttr "MaterialDigitPlateShape3.o" "MaterialDigitPlateShape.i1[3]";
connectAttr "MaterialDigitPlateCornerCut.o" "MaterialDigitPlateShape0.i1";
connectAttr "MaterialDigitPlateShoulder.o" "MaterialDigitPlateShape1.i1";
connectAttr "MaterialDigitPlateBasalMelanin.ocr" "MaterialDigitPlateShape2.i1";
connectAttr "MaterialDigitPlateDriftTension.ocr" "MaterialDigitPlateShape3.i1";
connectAttr "MaterialDigitPlatePerimeterHalf0.o" "MaterialDigitPlatePerimeterHalf.i1[0]"
		;
connectAttr "MaterialDigitPlateShape.o1" "MaterialDigitPlatePerimeterHalf0.i1";
connectAttr "MaterialDigitPlatePerimeterHalf.o1" "MaterialDigitPlatePerimeterLimit.ipr"
		;
connectAttr "MaterialDigitPlatePerimeterLimit.opr" "MaterialDigitPlatePerimeter.v"
		;
connectAttr "MaterialDigitPlateDistal.o1" "MaterialDigitPlateEndBedLimit.ipr";
connectAttr "MaterialDigitPlateEndBedLimit.opr" "MaterialDigitPlateEndBed.v";
connectAttr "MaterialDigitPlatePerimeter.ocr" "MaterialDigitPlateOccupiedLimit.ipr"
		;
connectAttr "MaterialDigitPlateOccupiedLimit.opr" "MaterialDigitPlateOccupied.v"
		;
connectAttr "MaterialDigitPlatePaleMoonX0.o" "MaterialDigitPlatePaleMoonX.i1[0]"
		;
connectAttr "MaterialDigitPlatePaleMoonX1.o" "MaterialDigitPlatePaleMoonX.i1[1]"
		;
connectAttr "MaterialDigitPlateBreadth.ocr" "MaterialDigitPlatePaleMoonX0.i1";
connectAttr "MaterialDigitPlateLength.ocr" "MaterialDigitPlatePaleMoonX1.i1";
connectAttr "MaterialDigitPlatePaleMoonY0.o" "MaterialDigitPlatePaleMoonY.i1[0]"
		;
connectAttr "MaterialDigitPlatePaleMoonY1.o" "MaterialDigitPlatePaleMoonY.i1[1]"
		;
connectAttr "MaterialDigitPlateBreadth.ocr" "MaterialDigitPlatePaleMoonY0.i1";
connectAttr "MaterialDigitPlateLength.ocr" "MaterialDigitPlatePaleMoonY1.i1";
connectAttr "MaterialDigitPlatePaleMoonX.o1" "MaterialDigitPlatePaleMoonUU.i1";
connectAttr "MaterialDigitPlatePaleMoonX.o1" "MaterialDigitPlatePaleMoonUU.i2";
connectAttr "MaterialDigitPlatePaleMoonY.o1" "MaterialDigitPlatePaleMoonVV.i1";
connectAttr "MaterialDigitPlatePaleMoonY.o1" "MaterialDigitPlatePaleMoonVV.i2";
connectAttr "MaterialDigitPlatePaleMoonRadius0.o" "MaterialDigitPlatePaleMoonRadius.i1[0]"
		;
connectAttr "MaterialDigitPlatePaleMoonRadius1.o" "MaterialDigitPlatePaleMoonRadius.i1[1]"
		;
connectAttr "MaterialDigitPlatePaleMoonUU.o" "MaterialDigitPlatePaleMoonRadius0.i1"
		;
connectAttr "MaterialDigitPlatePaleMoonVV.o" "MaterialDigitPlatePaleMoonRadius1.i1"
		;
connectAttr "MaterialDigitPlateLunulaHalf0.o" "MaterialDigitPlateLunulaHalf.i1[0]"
		;
connectAttr "MaterialDigitPlatePaleMoonRadius.o1" "MaterialDigitPlateLunulaHalf0.i1"
		;
connectAttr "MaterialDigitPlateLunulaHalf.o1" "MaterialDigitPlateLunulaLimit.ipr"
		;
connectAttr "MaterialDigitPlateLunulaLimit.opr" "MaterialDigitPlateLunula.v";
connectAttr "MaterialDigitPlateDistal.o1" "MaterialDigitPlateJoinLimit.ipr";
connectAttr "MaterialDigitPlateJoinLimit.opr" "MaterialDigitPlateJoin.v";
connectAttr "MaterialDigitPlateJoin.ocr" "MaterialDigitPlateClipped.i1";
connectAttr "MaterialDigitPlateCorneum.ocr" "MaterialDigitPlateClipped.i2";
connectAttr "MaterialDigitPlateMilk0.o" "MaterialDigitPlateMilk.i1[0]";
connectAttr "MaterialDigitPlateMilk1.o" "MaterialDigitPlateMilk.i1[1]";
connectAttr "MaterialDigitPlateMilk2.o" "MaterialDigitPlateMilk.i1[2]";
connectAttr "MaterialDigitPlateMilk3.o" "MaterialDigitPlateMilk.i1[3]";
connectAttr "MaterialDigitPlateLongFlutes.ocr" "MaterialDigitPlateMilk0.i1";
connectAttr "MaterialDigitPlateDriftTension.ocr" "MaterialDigitPlateMilk1.i1";
connectAttr "MaterialDigitPlateLay.ocr" "MaterialDigitPlateMilk2.i1";
connectAttr "MaterialDigitPlateCorneum.ocr" "MaterialDigitPlateMilk3.i1";
connectAttr "MaterialDigitPlateArc0.o" "MaterialDigitPlateArc.i1[0]";
connectAttr "MaterialDigitPlateArc1.o" "MaterialDigitPlateArc.i1[1]";
connectAttr "MaterialDigitPlateArc2.o" "MaterialDigitPlateArc.i1[2]";
connectAttr "MaterialDigitPlateArc3.o" "MaterialDigitPlateArc.i1[3]";
connectAttr "MaterialDigitPlateArchCurve.o" "MaterialDigitPlateArc0.i1";
connectAttr "MaterialDigitPlateLongFlutes.ocr" "MaterialDigitPlateArc1.i1";
connectAttr "MaterialDigitPlateLay.ocr" "MaterialDigitPlateArc2.i1";
connectAttr "MaterialDigitPlateClipped.o" "MaterialDigitPlateArc3.i1";
connectAttr "MaterialDigitPlatePolished0.o" "MaterialDigitPlatePolished.i1[0]";
connectAttr "MaterialDigitPlatePolished1.o" "MaterialDigitPlatePolished.i1[1]";
connectAttr "MaterialDigitPlatePolished2.o" "MaterialDigitPlatePolished.i1[2]";
connectAttr "MaterialDigitPlatePolished3.o" "MaterialDigitPlatePolished.i1[3]";
connectAttr "MaterialDigitPlateLongFlutes.ocr" "MaterialDigitPlatePolished0.i1";
connectAttr "MaterialDigitPlateClipped.o" "MaterialDigitPlatePolished1.i1";
connectAttr "MaterialDigitPlateLay.ocr" "MaterialDigitPlatePolished2.i1";
connectAttr "MaterialDigitPlateBasalMelanin.ocr" "MaterialDigitPlatePolished3.i1"
		;
connectAttr "MaterialDigitPlateMilk.o1" "MaterialDigitPlateColourInputLimit.ipr"
		;
connectAttr "MaterialDigitPlateArc.o1" "MaterialDigitPlateReliefInputLimit.ipr";
connectAttr "MaterialDigitPlatePolished.o1" "MaterialDigitPlateFinishInputLimit.ipr"
		;
connectAttr "MaterialDigitPlateColourInputLimit.opr" "MaterialDigitPlateBody.v";
connectAttr "MaterialDigitPlateFinishInputLimit.opr" "MaterialDigitPlateFinish.v"
		;
connectAttr "MaterialDigitPlateReliefInputLimit.opr" "MaterialDigitPlateFieldSection.v"
		;
connectAttr "MaterialDigitPlateBody.oc" "MaterialDigitPlate.base_color";
connectAttr "MaterialDigitPlateFinish.ocr" "MaterialDigitPlate.specular_roughness"
		;
connectAttr "MaterialDigitPlateImpression.o" "MaterialDigitPlate.n";
connectAttr "MaterialDigitPlateBody.oc" "MaterialDigitPlate.subsurface_color";
connectAttr "MaterialDigitPlateBody.oc" "MaterialDigitPlate.transmission_color";
connectAttr "MaterialDigitPlateOccupied.oc" "MaterialDigitPlate.opacity";
connectAttr "MaterialDigitPlateFieldSection.ocr" "MaterialDigitPlateImpression.bv"
		;
connectAttr "MaterialDigitPlate.out" "MaterialDigitPlateCasting.ss";
connectAttr "MaterialDigitPlateCouponShape.iog" "MaterialDigitPlateCasting.dsm" 
		-na;
connectAttr "MaterialDigitPlateCasting.msg" "materialInfo2.sg";
connectAttr "polyCube2.out" "polyBevel2.ip";
connectAttr "MaterialDigitPlateCouponShape.wm" "polyBevel2.mp";
connectAttr "MaterialDigitPlateFieldSection.ocr" "MaterialDigitPlateRead.i1x";
connectAttr "MaterialDigitPlateFinish.ocr" "MaterialDigitPlateRead.i1y";
connectAttr "MaterialDigitPlateOccupied.ocr" "MaterialDigitPlateRead.i1z";
connectAttr "MaterialSmallDigitBedBreadthFrame.o" "MaterialSmallDigitBedBreadth.uv"
		;
connectAttr "MaterialSmallDigitBedBreadthFrame.ofs" "MaterialSmallDigitBedBreadth.fs"
		;
connectAttr "MaterialSmallDigitBedLengthFrame.o" "MaterialSmallDigitBedLength.uv"
		;
connectAttr "MaterialSmallDigitBedLengthFrame.ofs" "MaterialSmallDigitBedLength.fs"
		;
connectAttr "MaterialSmallDigitBedVascularMatrix.o" "MaterialSmallDigitBedVascular.uv"
		;
connectAttr "MaterialSmallDigitBedVascularMatrix.ofs" "MaterialSmallDigitBedVascular.fs"
		;
connectAttr "MaterialSmallDigitBedBasalMelaninMatrix.o" "MaterialSmallDigitBedBasalMelanin.uv"
		;
connectAttr "MaterialSmallDigitBedBasalMelaninMatrix.ofs" "MaterialSmallDigitBedBasalMelanin.fs"
		;
connectAttr "MaterialSmallDigitBedDriftTensionMatrix.o" "MaterialSmallDigitBedDriftTension.uv"
		;
connectAttr "MaterialSmallDigitBedDriftTensionMatrix.ofs" "MaterialSmallDigitBedDriftTension.fs"
		;
connectAttr "MaterialSmallDigitBedCorneumMatrix.o" "MaterialSmallDigitBedCorneum.uv"
		;
connectAttr "MaterialSmallDigitBedCorneumMatrix.ofs" "MaterialSmallDigitBedCorneum.fs"
		;
connectAttr "MaterialSmallDigitBedLayMatrix.o" "MaterialSmallDigitBedLay.uv";
connectAttr "MaterialSmallDigitBedLayMatrix.ofs" "MaterialSmallDigitBedLay.fs";
connectAttr "MaterialSmallDigitBedArch0.o" "MaterialSmallDigitBedArch.i1[0]";
connectAttr "MaterialSmallDigitBedBreadth.ocr" "MaterialSmallDigitBedArch0.i1";
connectAttr "MaterialSmallDigitBedArch.o1" "MaterialSmallDigitBedArchCurve.i1";
connectAttr "MaterialSmallDigitBedArch.o1" "MaterialSmallDigitBedArchCurve.i2";
connectAttr "MaterialSmallDigitBedDistal0.o" "MaterialSmallDigitBedDistal.i1[0]"
		;
connectAttr "MaterialSmallDigitBedDistal1.o" "MaterialSmallDigitBedDistal.i1[1]"
		;
connectAttr "MaterialSmallDigitBedDistal2.o" "MaterialSmallDigitBedDistal.i1[2]"
		;
connectAttr "MaterialSmallDigitBedLength.ocr" "MaterialSmallDigitBedDistal0.i1";
connectAttr "MaterialSmallDigitBedArchCurve.o" "MaterialSmallDigitBedDistal1.i1"
		;
connectAttr "MaterialSmallDigitBedDriftTension.ocr" "MaterialSmallDigitBedDistal2.i1"
		;
connectAttr "MaterialSmallDigitBedPlateGrowth0.o" "MaterialSmallDigitBedPlateGrowth.i1[0]"
		;
connectAttr "MaterialSmallDigitBedPlateGrowth1.o" "MaterialSmallDigitBedPlateGrowth.i1[1]"
		;
connectAttr "MaterialSmallDigitBedPlateGrowth2.o" "MaterialSmallDigitBedPlateGrowth.i1[2]"
		;
connectAttr "MaterialSmallDigitBedBreadth.ocr" "MaterialSmallDigitBedPlateGrowth0.i1"
		;
connectAttr "MaterialSmallDigitBedDriftTension.ocr" "MaterialSmallDigitBedPlateGrowth1.i1"
		;
connectAttr "MaterialSmallDigitBedBasalMelanin.ocr" "MaterialSmallDigitBedPlateGrowth2.i1"
		;
connectAttr "MaterialSmallDigitBedPlateGrowth.o1" "MaterialSmallDigitBedLongFlutesLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedLongFlutesLimit.opr" "MaterialSmallDigitBedLongFlutes.v"
		;
connectAttr "MaterialSmallDigitBedArchCurve.o" "MaterialSmallDigitBedCornerCut.i1"
		;
connectAttr "MaterialSmallDigitBedArchCurve.o" "MaterialSmallDigitBedCornerCut.i2"
		;
connectAttr "MaterialSmallDigitBedRising0.o" "MaterialSmallDigitBedRising.i1[0]"
		;
connectAttr "MaterialSmallDigitBedLength.ocr" "MaterialSmallDigitBedRising0.i1";
connectAttr "MaterialSmallDigitBedRising.o1" "MaterialSmallDigitBedShoulder.i1";
connectAttr "MaterialSmallDigitBedRising.o1" "MaterialSmallDigitBedShoulder.i2";
connectAttr "MaterialSmallDigitBedShape0.o" "MaterialSmallDigitBedShape.i1[0]";
connectAttr "MaterialSmallDigitBedShape1.o" "MaterialSmallDigitBedShape.i1[1]";
connectAttr "MaterialSmallDigitBedShape2.o" "MaterialSmallDigitBedShape.i1[2]";
connectAttr "MaterialSmallDigitBedShape3.o" "MaterialSmallDigitBedShape.i1[3]";
connectAttr "MaterialSmallDigitBedCornerCut.o" "MaterialSmallDigitBedShape0.i1";
connectAttr "MaterialSmallDigitBedShoulder.o" "MaterialSmallDigitBedShape1.i1";
connectAttr "MaterialSmallDigitBedBasalMelanin.ocr" "MaterialSmallDigitBedShape2.i1"
		;
connectAttr "MaterialSmallDigitBedDriftTension.ocr" "MaterialSmallDigitBedShape3.i1"
		;
connectAttr "MaterialSmallDigitBedPerimeterHalf0.o" "MaterialSmallDigitBedPerimeterHalf.i1[0]"
		;
connectAttr "MaterialSmallDigitBedShape.o1" "MaterialSmallDigitBedPerimeterHalf0.i1"
		;
connectAttr "MaterialSmallDigitBedPerimeterHalf.o1" "MaterialSmallDigitBedPerimeterLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedPerimeterLimit.opr" "MaterialSmallDigitBedPerimeter.v"
		;
connectAttr "MaterialSmallDigitBedDistal.o1" "MaterialSmallDigitBedEndBedLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedEndBedLimit.opr" "MaterialSmallDigitBedEndBed.v"
		;
connectAttr "MaterialSmallDigitBedPerimeter.ocr" "MaterialSmallDigitBedBedEnd.i1"
		;
connectAttr "MaterialSmallDigitBedEndBed.ocr" "MaterialSmallDigitBedBedEnd.i2";
connectAttr "MaterialSmallDigitBedBedEnd.o" "MaterialSmallDigitBedOccupiedLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedOccupiedLimit.opr" "MaterialSmallDigitBedOccupied.v"
		;
connectAttr "MaterialSmallDigitBedPaleMoonX0.o" "MaterialSmallDigitBedPaleMoonX.i1[0]"
		;
connectAttr "MaterialSmallDigitBedPaleMoonX1.o" "MaterialSmallDigitBedPaleMoonX.i1[1]"
		;
connectAttr "MaterialSmallDigitBedBreadth.ocr" "MaterialSmallDigitBedPaleMoonX0.i1"
		;
connectAttr "MaterialSmallDigitBedLength.ocr" "MaterialSmallDigitBedPaleMoonX1.i1"
		;
connectAttr "MaterialSmallDigitBedPaleMoonY0.o" "MaterialSmallDigitBedPaleMoonY.i1[0]"
		;
connectAttr "MaterialSmallDigitBedPaleMoonY1.o" "MaterialSmallDigitBedPaleMoonY.i1[1]"
		;
connectAttr "MaterialSmallDigitBedBreadth.ocr" "MaterialSmallDigitBedPaleMoonY0.i1"
		;
connectAttr "MaterialSmallDigitBedLength.ocr" "MaterialSmallDigitBedPaleMoonY1.i1"
		;
connectAttr "MaterialSmallDigitBedPaleMoonX.o1" "MaterialSmallDigitBedPaleMoonUU.i1"
		;
connectAttr "MaterialSmallDigitBedPaleMoonX.o1" "MaterialSmallDigitBedPaleMoonUU.i2"
		;
connectAttr "MaterialSmallDigitBedPaleMoonY.o1" "MaterialSmallDigitBedPaleMoonVV.i1"
		;
connectAttr "MaterialSmallDigitBedPaleMoonY.o1" "MaterialSmallDigitBedPaleMoonVV.i2"
		;
connectAttr "MaterialSmallDigitBedPaleMoonRadius0.o" "MaterialSmallDigitBedPaleMoonRadius.i1[0]"
		;
connectAttr "MaterialSmallDigitBedPaleMoonRadius1.o" "MaterialSmallDigitBedPaleMoonRadius.i1[1]"
		;
connectAttr "MaterialSmallDigitBedPaleMoonUU.o" "MaterialSmallDigitBedPaleMoonRadius0.i1"
		;
connectAttr "MaterialSmallDigitBedPaleMoonVV.o" "MaterialSmallDigitBedPaleMoonRadius1.i1"
		;
connectAttr "MaterialSmallDigitBedLunulaHalf0.o" "MaterialSmallDigitBedLunulaHalf.i1[0]"
		;
connectAttr "MaterialSmallDigitBedPaleMoonRadius.o1" "MaterialSmallDigitBedLunulaHalf0.i1"
		;
connectAttr "MaterialSmallDigitBedLunulaHalf.o1" "MaterialSmallDigitBedLunulaLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedLunulaLimit.opr" "MaterialSmallDigitBedLunula.v"
		;
connectAttr "MaterialSmallDigitBedDistal.o1" "MaterialSmallDigitBedJoinLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedJoinLimit.opr" "MaterialSmallDigitBedJoin.v";
connectAttr "MaterialSmallDigitBedNarrowPinkMatrix.o" "MaterialSmallDigitBedNarrowPink.uv"
		;
connectAttr "MaterialSmallDigitBedNarrowPinkMatrix.ofs" "MaterialSmallDigitBedNarrowPink.fs"
		;
connectAttr "MaterialSmallDigitBedDermalRed0.o" "MaterialSmallDigitBedDermalRed.i1[0]"
		;
connectAttr "MaterialSmallDigitBedDermalRed1.o" "MaterialSmallDigitBedDermalRed.i1[1]"
		;
connectAttr "MaterialSmallDigitBedDermalRed2.o" "MaterialSmallDigitBedDermalRed.i1[2]"
		;
connectAttr "MaterialSmallDigitBedDermalRed3.o" "MaterialSmallDigitBedDermalRed.i1[3]"
		;
connectAttr "MaterialSmallDigitBedDermalRed4.o" "MaterialSmallDigitBedDermalRed.i1[4]"
		;
connectAttr "MaterialSmallDigitBedNarrowPink.ocr" "MaterialSmallDigitBedDermalRed0.i1"
		;
connectAttr "MaterialSmallDigitBedVascular.ocr" "MaterialSmallDigitBedDermalRed1.i1"
		;
connectAttr "MaterialSmallDigitBedLunula.ocr" "MaterialSmallDigitBedDermalRed2.i1"
		;
connectAttr "MaterialSmallDigitBedLay.ocr" "MaterialSmallDigitBedDermalRed3.i1";
connectAttr "MaterialSmallDigitBedJoin.ocr" "MaterialSmallDigitBedDermalRed4.i1"
		;
connectAttr "MaterialSmallDigitBedSoftBed0.o" "MaterialSmallDigitBedSoftBed.i1[0]"
		;
connectAttr "MaterialSmallDigitBedSoftBed1.o" "MaterialSmallDigitBedSoftBed.i1[1]"
		;
connectAttr "MaterialSmallDigitBedSoftBed2.o" "MaterialSmallDigitBedSoftBed.i1[2]"
		;
connectAttr "MaterialSmallDigitBedLongFlutes.ocr" "MaterialSmallDigitBedSoftBed0.i1"
		;
connectAttr "MaterialSmallDigitBedLay.ocr" "MaterialSmallDigitBedSoftBed1.i1";
connectAttr "MaterialSmallDigitBedVascular.ocr" "MaterialSmallDigitBedSoftBed2.i1"
		;
connectAttr "MaterialSmallDigitBedNap0.o" "MaterialSmallDigitBedNap.i1[0]";
connectAttr "MaterialSmallDigitBedNap1.o" "MaterialSmallDigitBedNap.i1[1]";
connectAttr "MaterialSmallDigitBedNarrowPink.ocr" "MaterialSmallDigitBedNap0.i1"
		;
connectAttr "MaterialSmallDigitBedCorneum.ocr" "MaterialSmallDigitBedNap1.i1";
connectAttr "MaterialSmallDigitBedDermalRed.o1" "MaterialSmallDigitBedColourInputLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedSoftBed.o1" "MaterialSmallDigitBedReliefInputLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedNap.o1" "MaterialSmallDigitBedFinishInputLimit.ipr"
		;
connectAttr "MaterialSmallDigitBedColourInputLimit.opr" "MaterialSmallDigitBedBody.v"
		;
connectAttr "MaterialSmallDigitBedFinishInputLimit.opr" "MaterialSmallDigitBedFinish.v"
		;
connectAttr "MaterialSmallDigitBedReliefInputLimit.opr" "MaterialSmallDigitBedFieldSection.v"
		;
connectAttr "MaterialSmallDigitBedBody.oc" "MaterialSmallDigitBed.base_color";
connectAttr "MaterialSmallDigitBedFinish.ocr" "MaterialSmallDigitBed.specular_roughness"
		;
connectAttr "MaterialSmallDigitBedImpression.o" "MaterialSmallDigitBed.n";
connectAttr "MaterialSmallDigitBedBody.oc" "MaterialSmallDigitBed.subsurface_color"
		;
connectAttr "MaterialSmallDigitBedOccupied.oc" "MaterialSmallDigitBed.opacity";
connectAttr "MaterialSmallDigitBedFieldSection.ocr" "MaterialSmallDigitBedImpression.bv"
		;
connectAttr "MaterialSmallDigitBed.out" "MaterialSmallDigitBedCasting.ss";
connectAttr "MaterialSmallDigitBedCouponShape.iog" "MaterialSmallDigitBedCasting.dsm"
		 -na;
connectAttr "MaterialSmallDigitBedCasting.msg" "materialInfo3.sg";
connectAttr "polyCube3.out" "polyBevel3.ip";
connectAttr "MaterialSmallDigitBedCouponShape.wm" "polyBevel3.mp";
connectAttr "MaterialSmallDigitBedFieldSection.ocr" "MaterialSmallDigitBedRead.i1x"
		;
connectAttr "MaterialSmallDigitBedFinish.ocr" "MaterialSmallDigitBedRead.i1y";
connectAttr "MaterialSmallDigitBedOccupied.ocr" "MaterialSmallDigitBedRead.i1z";
connectAttr "MaterialSmallDigitPlateBreadthFrame.o" "MaterialSmallDigitPlateBreadth.uv"
		;
connectAttr "MaterialSmallDigitPlateBreadthFrame.ofs" "MaterialSmallDigitPlateBreadth.fs"
		;
connectAttr "MaterialSmallDigitPlateLengthFrame.o" "MaterialSmallDigitPlateLength.uv"
		;
connectAttr "MaterialSmallDigitPlateLengthFrame.ofs" "MaterialSmallDigitPlateLength.fs"
		;
connectAttr "MaterialSmallDigitPlateVascularMatrix.o" "MaterialSmallDigitPlateVascular.uv"
		;
connectAttr "MaterialSmallDigitPlateVascularMatrix.ofs" "MaterialSmallDigitPlateVascular.fs"
		;
connectAttr "MaterialSmallDigitPlateBasalMelaninMatrix.o" "MaterialSmallDigitPlateBasalMelanin.uv"
		;
connectAttr "MaterialSmallDigitPlateBasalMelaninMatrix.ofs" "MaterialSmallDigitPlateBasalMelanin.fs"
		;
connectAttr "MaterialSmallDigitPlateDriftTensionMatrix.o" "MaterialSmallDigitPlateDriftTension.uv"
		;
connectAttr "MaterialSmallDigitPlateDriftTensionMatrix.ofs" "MaterialSmallDigitPlateDriftTension.fs"
		;
connectAttr "MaterialSmallDigitPlateCorneumMatrix.o" "MaterialSmallDigitPlateCorneum.uv"
		;
connectAttr "MaterialSmallDigitPlateCorneumMatrix.ofs" "MaterialSmallDigitPlateCorneum.fs"
		;
connectAttr "MaterialSmallDigitPlateLayMatrix.o" "MaterialSmallDigitPlateLay.uv"
		;
connectAttr "MaterialSmallDigitPlateLayMatrix.ofs" "MaterialSmallDigitPlateLay.fs"
		;
connectAttr "MaterialSmallDigitPlateArch0.o" "MaterialSmallDigitPlateArch.i1[0]"
		;
connectAttr "MaterialSmallDigitPlateBreadth.ocr" "MaterialSmallDigitPlateArch0.i1"
		;
connectAttr "MaterialSmallDigitPlateArch.o1" "MaterialSmallDigitPlateArchCurve.i1"
		;
connectAttr "MaterialSmallDigitPlateArch.o1" "MaterialSmallDigitPlateArchCurve.i2"
		;
connectAttr "MaterialSmallDigitPlateDistal0.o" "MaterialSmallDigitPlateDistal.i1[0]"
		;
connectAttr "MaterialSmallDigitPlateDistal1.o" "MaterialSmallDigitPlateDistal.i1[1]"
		;
connectAttr "MaterialSmallDigitPlateDistal2.o" "MaterialSmallDigitPlateDistal.i1[2]"
		;
connectAttr "MaterialSmallDigitPlateLength.ocr" "MaterialSmallDigitPlateDistal0.i1"
		;
connectAttr "MaterialSmallDigitPlateArchCurve.o" "MaterialSmallDigitPlateDistal1.i1"
		;
connectAttr "MaterialSmallDigitPlateDriftTension.ocr" "MaterialSmallDigitPlateDistal2.i1"
		;
connectAttr "MaterialSmallDigitPlatePlateGrowth0.o" "MaterialSmallDigitPlatePlateGrowth.i1[0]"
		;
connectAttr "MaterialSmallDigitPlatePlateGrowth1.o" "MaterialSmallDigitPlatePlateGrowth.i1[1]"
		;
connectAttr "MaterialSmallDigitPlatePlateGrowth2.o" "MaterialSmallDigitPlatePlateGrowth.i1[2]"
		;
connectAttr "MaterialSmallDigitPlateBreadth.ocr" "MaterialSmallDigitPlatePlateGrowth0.i1"
		;
connectAttr "MaterialSmallDigitPlateDriftTension.ocr" "MaterialSmallDigitPlatePlateGrowth1.i1"
		;
connectAttr "MaterialSmallDigitPlateBasalMelanin.ocr" "MaterialSmallDigitPlatePlateGrowth2.i1"
		;
connectAttr "MaterialSmallDigitPlatePlateGrowth.o1" "MaterialSmallDigitPlateLongFlutesLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateLongFlutesLimit.opr" "MaterialSmallDigitPlateLongFlutes.v"
		;
connectAttr "MaterialSmallDigitPlateArchCurve.o" "MaterialSmallDigitPlateCornerCut.i1"
		;
connectAttr "MaterialSmallDigitPlateArchCurve.o" "MaterialSmallDigitPlateCornerCut.i2"
		;
connectAttr "MaterialSmallDigitPlateRising0.o" "MaterialSmallDigitPlateRising.i1[0]"
		;
connectAttr "MaterialSmallDigitPlateLength.ocr" "MaterialSmallDigitPlateRising0.i1"
		;
connectAttr "MaterialSmallDigitPlateRising.o1" "MaterialSmallDigitPlateShoulder.i1"
		;
connectAttr "MaterialSmallDigitPlateRising.o1" "MaterialSmallDigitPlateShoulder.i2"
		;
connectAttr "MaterialSmallDigitPlateShape0.o" "MaterialSmallDigitPlateShape.i1[0]"
		;
connectAttr "MaterialSmallDigitPlateShape1.o" "MaterialSmallDigitPlateShape.i1[1]"
		;
connectAttr "MaterialSmallDigitPlateShape2.o" "MaterialSmallDigitPlateShape.i1[2]"
		;
connectAttr "MaterialSmallDigitPlateShape3.o" "MaterialSmallDigitPlateShape.i1[3]"
		;
connectAttr "MaterialSmallDigitPlateCornerCut.o" "MaterialSmallDigitPlateShape0.i1"
		;
connectAttr "MaterialSmallDigitPlateShoulder.o" "MaterialSmallDigitPlateShape1.i1"
		;
connectAttr "MaterialSmallDigitPlateBasalMelanin.ocr" "MaterialSmallDigitPlateShape2.i1"
		;
connectAttr "MaterialSmallDigitPlateDriftTension.ocr" "MaterialSmallDigitPlateShape3.i1"
		;
connectAttr "MaterialSmallDigitPlatePerimeterHalf0.o" "MaterialSmallDigitPlatePerimeterHalf.i1[0]"
		;
connectAttr "MaterialSmallDigitPlateShape.o1" "MaterialSmallDigitPlatePerimeterHalf0.i1"
		;
connectAttr "MaterialSmallDigitPlatePerimeterHalf.o1" "MaterialSmallDigitPlatePerimeterLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlatePerimeterLimit.opr" "MaterialSmallDigitPlatePerimeter.v"
		;
connectAttr "MaterialSmallDigitPlateDistal.o1" "MaterialSmallDigitPlateEndBedLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateEndBedLimit.opr" "MaterialSmallDigitPlateEndBed.v"
		;
connectAttr "MaterialSmallDigitPlatePerimeter.ocr" "MaterialSmallDigitPlateOccupiedLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateOccupiedLimit.opr" "MaterialSmallDigitPlateOccupied.v"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonX0.o" "MaterialSmallDigitPlatePaleMoonX.i1[0]"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonX1.o" "MaterialSmallDigitPlatePaleMoonX.i1[1]"
		;
connectAttr "MaterialSmallDigitPlateBreadth.ocr" "MaterialSmallDigitPlatePaleMoonX0.i1"
		;
connectAttr "MaterialSmallDigitPlateLength.ocr" "MaterialSmallDigitPlatePaleMoonX1.i1"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonY0.o" "MaterialSmallDigitPlatePaleMoonY.i1[0]"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonY1.o" "MaterialSmallDigitPlatePaleMoonY.i1[1]"
		;
connectAttr "MaterialSmallDigitPlateBreadth.ocr" "MaterialSmallDigitPlatePaleMoonY0.i1"
		;
connectAttr "MaterialSmallDigitPlateLength.ocr" "MaterialSmallDigitPlatePaleMoonY1.i1"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonX.o1" "MaterialSmallDigitPlatePaleMoonUU.i1"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonX.o1" "MaterialSmallDigitPlatePaleMoonUU.i2"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonY.o1" "MaterialSmallDigitPlatePaleMoonVV.i1"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonY.o1" "MaterialSmallDigitPlatePaleMoonVV.i2"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonRadius0.o" "MaterialSmallDigitPlatePaleMoonRadius.i1[0]"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonRadius1.o" "MaterialSmallDigitPlatePaleMoonRadius.i1[1]"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonUU.o" "MaterialSmallDigitPlatePaleMoonRadius0.i1"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonVV.o" "MaterialSmallDigitPlatePaleMoonRadius1.i1"
		;
connectAttr "MaterialSmallDigitPlateLunulaHalf0.o" "MaterialSmallDigitPlateLunulaHalf.i1[0]"
		;
connectAttr "MaterialSmallDigitPlatePaleMoonRadius.o1" "MaterialSmallDigitPlateLunulaHalf0.i1"
		;
connectAttr "MaterialSmallDigitPlateLunulaHalf.o1" "MaterialSmallDigitPlateLunulaLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateLunulaLimit.opr" "MaterialSmallDigitPlateLunula.v"
		;
connectAttr "MaterialSmallDigitPlateDistal.o1" "MaterialSmallDigitPlateJoinLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateJoinLimit.opr" "MaterialSmallDigitPlateJoin.v"
		;
connectAttr "MaterialSmallDigitPlateJoin.ocr" "MaterialSmallDigitPlateClipped.i1"
		;
connectAttr "MaterialSmallDigitPlateCorneum.ocr" "MaterialSmallDigitPlateClipped.i2"
		;
connectAttr "MaterialSmallDigitPlateMilk0.o" "MaterialSmallDigitPlateMilk.i1[0]"
		;
connectAttr "MaterialSmallDigitPlateMilk1.o" "MaterialSmallDigitPlateMilk.i1[1]"
		;
connectAttr "MaterialSmallDigitPlateMilk2.o" "MaterialSmallDigitPlateMilk.i1[2]"
		;
connectAttr "MaterialSmallDigitPlateMilk3.o" "MaterialSmallDigitPlateMilk.i1[3]"
		;
connectAttr "MaterialSmallDigitPlateLongFlutes.ocr" "MaterialSmallDigitPlateMilk0.i1"
		;
connectAttr "MaterialSmallDigitPlateDriftTension.ocr" "MaterialSmallDigitPlateMilk1.i1"
		;
connectAttr "MaterialSmallDigitPlateLay.ocr" "MaterialSmallDigitPlateMilk2.i1";
connectAttr "MaterialSmallDigitPlateCorneum.ocr" "MaterialSmallDigitPlateMilk3.i1"
		;
connectAttr "MaterialSmallDigitPlateArc0.o" "MaterialSmallDigitPlateArc.i1[0]";
connectAttr "MaterialSmallDigitPlateArc1.o" "MaterialSmallDigitPlateArc.i1[1]";
connectAttr "MaterialSmallDigitPlateArc2.o" "MaterialSmallDigitPlateArc.i1[2]";
connectAttr "MaterialSmallDigitPlateArc3.o" "MaterialSmallDigitPlateArc.i1[3]";
connectAttr "MaterialSmallDigitPlateArchCurve.o" "MaterialSmallDigitPlateArc0.i1"
		;
connectAttr "MaterialSmallDigitPlateLongFlutes.ocr" "MaterialSmallDigitPlateArc1.i1"
		;
connectAttr "MaterialSmallDigitPlateLay.ocr" "MaterialSmallDigitPlateArc2.i1";
connectAttr "MaterialSmallDigitPlateClipped.o" "MaterialSmallDigitPlateArc3.i1";
connectAttr "MaterialSmallDigitPlatePolished0.o" "MaterialSmallDigitPlatePolished.i1[0]"
		;
connectAttr "MaterialSmallDigitPlatePolished1.o" "MaterialSmallDigitPlatePolished.i1[1]"
		;
connectAttr "MaterialSmallDigitPlatePolished2.o" "MaterialSmallDigitPlatePolished.i1[2]"
		;
connectAttr "MaterialSmallDigitPlatePolished3.o" "MaterialSmallDigitPlatePolished.i1[3]"
		;
connectAttr "MaterialSmallDigitPlateLongFlutes.ocr" "MaterialSmallDigitPlatePolished0.i1"
		;
connectAttr "MaterialSmallDigitPlateClipped.o" "MaterialSmallDigitPlatePolished1.i1"
		;
connectAttr "MaterialSmallDigitPlateLay.ocr" "MaterialSmallDigitPlatePolished2.i1"
		;
connectAttr "MaterialSmallDigitPlateBasalMelanin.ocr" "MaterialSmallDigitPlatePolished3.i1"
		;
connectAttr "MaterialSmallDigitPlateMilk.o1" "MaterialSmallDigitPlateColourInputLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateArc.o1" "MaterialSmallDigitPlateReliefInputLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlatePolished.o1" "MaterialSmallDigitPlateFinishInputLimit.ipr"
		;
connectAttr "MaterialSmallDigitPlateColourInputLimit.opr" "MaterialSmallDigitPlateBody.v"
		;
connectAttr "MaterialSmallDigitPlateFinishInputLimit.opr" "MaterialSmallDigitPlateFinish.v"
		;
connectAttr "MaterialSmallDigitPlateReliefInputLimit.opr" "MaterialSmallDigitPlateFieldSection.v"
		;
connectAttr "MaterialSmallDigitPlateBody.oc" "MaterialSmallDigitPlate.base_color"
		;
connectAttr "MaterialSmallDigitPlateFinish.ocr" "MaterialSmallDigitPlate.specular_roughness"
		;
connectAttr "MaterialSmallDigitPlateImpression.o" "MaterialSmallDigitPlate.n";
connectAttr "MaterialSmallDigitPlateBody.oc" "MaterialSmallDigitPlate.subsurface_color"
		;
connectAttr "MaterialSmallDigitPlateBody.oc" "MaterialSmallDigitPlate.transmission_color"
		;
connectAttr "MaterialSmallDigitPlateOccupied.oc" "MaterialSmallDigitPlate.opacity"
		;
connectAttr "MaterialSmallDigitPlateFieldSection.ocr" "MaterialSmallDigitPlateImpression.bv"
		;
connectAttr "MaterialSmallDigitPlate.out" "MaterialSmallDigitPlateCasting.ss";
connectAttr "MaterialSmallDigitPlateCouponShape.iog" "MaterialSmallDigitPlateCasting.dsm"
		 -na;
connectAttr "MaterialSmallDigitPlateCasting.msg" "materialInfo4.sg";
connectAttr "polyCube4.out" "polyBevel4.ip";
connectAttr "MaterialSmallDigitPlateCouponShape.wm" "polyBevel4.mp";
connectAttr "MaterialSmallDigitPlateFieldSection.ocr" "MaterialSmallDigitPlateRead.i1x"
		;
connectAttr "MaterialSmallDigitPlateFinish.ocr" "MaterialSmallDigitPlateRead.i1y"
		;
connectAttr "MaterialSmallDigitPlateOccupied.ocr" "MaterialSmallDigitPlateRead.i1z"
		;
connectAttr "MaterialToeDigitBedBreadthFrame.o" "MaterialToeDigitBedBreadth.uv";
connectAttr "MaterialToeDigitBedBreadthFrame.ofs" "MaterialToeDigitBedBreadth.fs"
		;
connectAttr "MaterialToeDigitBedLengthFrame.o" "MaterialToeDigitBedLength.uv";
connectAttr "MaterialToeDigitBedLengthFrame.ofs" "MaterialToeDigitBedLength.fs";
connectAttr "MaterialToeDigitBedVascularMatrix.o" "MaterialToeDigitBedVascular.uv"
		;
connectAttr "MaterialToeDigitBedVascularMatrix.ofs" "MaterialToeDigitBedVascular.fs"
		;
connectAttr "MaterialToeDigitBedBasalMelaninMatrix.o" "MaterialToeDigitBedBasalMelanin.uv"
		;
connectAttr "MaterialToeDigitBedBasalMelaninMatrix.ofs" "MaterialToeDigitBedBasalMelanin.fs"
		;
connectAttr "MaterialToeDigitBedDriftTensionMatrix.o" "MaterialToeDigitBedDriftTension.uv"
		;
connectAttr "MaterialToeDigitBedDriftTensionMatrix.ofs" "MaterialToeDigitBedDriftTension.fs"
		;
connectAttr "MaterialToeDigitBedCorneumMatrix.o" "MaterialToeDigitBedCorneum.uv"
		;
connectAttr "MaterialToeDigitBedCorneumMatrix.ofs" "MaterialToeDigitBedCorneum.fs"
		;
connectAttr "MaterialToeDigitBedLayMatrix.o" "MaterialToeDigitBedLay.uv";
connectAttr "MaterialToeDigitBedLayMatrix.ofs" "MaterialToeDigitBedLay.fs";
connectAttr "MaterialToeDigitBedArch0.o" "MaterialToeDigitBedArch.i1[0]";
connectAttr "MaterialToeDigitBedBreadth.ocr" "MaterialToeDigitBedArch0.i1";
connectAttr "MaterialToeDigitBedArch.o1" "MaterialToeDigitBedArchCurve.i1";
connectAttr "MaterialToeDigitBedArch.o1" "MaterialToeDigitBedArchCurve.i2";
connectAttr "MaterialToeDigitBedDistal0.o" "MaterialToeDigitBedDistal.i1[0]";
connectAttr "MaterialToeDigitBedDistal1.o" "MaterialToeDigitBedDistal.i1[1]";
connectAttr "MaterialToeDigitBedDistal2.o" "MaterialToeDigitBedDistal.i1[2]";
connectAttr "MaterialToeDigitBedLength.ocr" "MaterialToeDigitBedDistal0.i1";
connectAttr "MaterialToeDigitBedArchCurve.o" "MaterialToeDigitBedDistal1.i1";
connectAttr "MaterialToeDigitBedDriftTension.ocr" "MaterialToeDigitBedDistal2.i1"
		;
connectAttr "MaterialToeDigitBedPlateGrowth0.o" "MaterialToeDigitBedPlateGrowth.i1[0]"
		;
connectAttr "MaterialToeDigitBedPlateGrowth1.o" "MaterialToeDigitBedPlateGrowth.i1[1]"
		;
connectAttr "MaterialToeDigitBedPlateGrowth2.o" "MaterialToeDigitBedPlateGrowth.i1[2]"
		;
connectAttr "MaterialToeDigitBedBreadth.ocr" "MaterialToeDigitBedPlateGrowth0.i1"
		;
connectAttr "MaterialToeDigitBedDriftTension.ocr" "MaterialToeDigitBedPlateGrowth1.i1"
		;
connectAttr "MaterialToeDigitBedBasalMelanin.ocr" "MaterialToeDigitBedPlateGrowth2.i1"
		;
connectAttr "MaterialToeDigitBedPlateGrowth.o1" "MaterialToeDigitBedLongFlutesLimit.ipr"
		;
connectAttr "MaterialToeDigitBedLongFlutesLimit.opr" "MaterialToeDigitBedLongFlutes.v"
		;
connectAttr "MaterialToeDigitBedArchCurve.o" "MaterialToeDigitBedCornerCut.i1";
connectAttr "MaterialToeDigitBedArchCurve.o" "MaterialToeDigitBedCornerCut.i2";
connectAttr "MaterialToeDigitBedRising0.o" "MaterialToeDigitBedRising.i1[0]";
connectAttr "MaterialToeDigitBedLength.ocr" "MaterialToeDigitBedRising0.i1";
connectAttr "MaterialToeDigitBedRising.o1" "MaterialToeDigitBedShoulder.i1";
connectAttr "MaterialToeDigitBedRising.o1" "MaterialToeDigitBedShoulder.i2";
connectAttr "MaterialToeDigitBedShape0.o" "MaterialToeDigitBedShape.i1[0]";
connectAttr "MaterialToeDigitBedShape1.o" "MaterialToeDigitBedShape.i1[1]";
connectAttr "MaterialToeDigitBedShape2.o" "MaterialToeDigitBedShape.i1[2]";
connectAttr "MaterialToeDigitBedShape3.o" "MaterialToeDigitBedShape.i1[3]";
connectAttr "MaterialToeDigitBedCornerCut.o" "MaterialToeDigitBedShape0.i1";
connectAttr "MaterialToeDigitBedShoulder.o" "MaterialToeDigitBedShape1.i1";
connectAttr "MaterialToeDigitBedBasalMelanin.ocr" "MaterialToeDigitBedShape2.i1"
		;
connectAttr "MaterialToeDigitBedDriftTension.ocr" "MaterialToeDigitBedShape3.i1"
		;
connectAttr "MaterialToeDigitBedPerimeterHalf0.o" "MaterialToeDigitBedPerimeterHalf.i1[0]"
		;
connectAttr "MaterialToeDigitBedShape.o1" "MaterialToeDigitBedPerimeterHalf0.i1"
		;
connectAttr "MaterialToeDigitBedPerimeterHalf.o1" "MaterialToeDigitBedPerimeterLimit.ipr"
		;
connectAttr "MaterialToeDigitBedPerimeterLimit.opr" "MaterialToeDigitBedPerimeter.v"
		;
connectAttr "MaterialToeDigitBedDistal.o1" "MaterialToeDigitBedEndBedLimit.ipr";
connectAttr "MaterialToeDigitBedEndBedLimit.opr" "MaterialToeDigitBedEndBed.v";
connectAttr "MaterialToeDigitBedPerimeter.ocr" "MaterialToeDigitBedBedEnd.i1";
connectAttr "MaterialToeDigitBedEndBed.ocr" "MaterialToeDigitBedBedEnd.i2";
connectAttr "MaterialToeDigitBedBedEnd.o" "MaterialToeDigitBedOccupiedLimit.ipr"
		;
connectAttr "MaterialToeDigitBedOccupiedLimit.opr" "MaterialToeDigitBedOccupied.v"
		;
connectAttr "MaterialToeDigitBedPaleMoonX0.o" "MaterialToeDigitBedPaleMoonX.i1[0]"
		;
connectAttr "MaterialToeDigitBedPaleMoonX1.o" "MaterialToeDigitBedPaleMoonX.i1[1]"
		;
connectAttr "MaterialToeDigitBedBreadth.ocr" "MaterialToeDigitBedPaleMoonX0.i1";
connectAttr "MaterialToeDigitBedLength.ocr" "MaterialToeDigitBedPaleMoonX1.i1";
connectAttr "MaterialToeDigitBedPaleMoonY0.o" "MaterialToeDigitBedPaleMoonY.i1[0]"
		;
connectAttr "MaterialToeDigitBedPaleMoonY1.o" "MaterialToeDigitBedPaleMoonY.i1[1]"
		;
connectAttr "MaterialToeDigitBedBreadth.ocr" "MaterialToeDigitBedPaleMoonY0.i1";
connectAttr "MaterialToeDigitBedLength.ocr" "MaterialToeDigitBedPaleMoonY1.i1";
connectAttr "MaterialToeDigitBedPaleMoonX.o1" "MaterialToeDigitBedPaleMoonUU.i1"
		;
connectAttr "MaterialToeDigitBedPaleMoonX.o1" "MaterialToeDigitBedPaleMoonUU.i2"
		;
connectAttr "MaterialToeDigitBedPaleMoonY.o1" "MaterialToeDigitBedPaleMoonVV.i1"
		;
connectAttr "MaterialToeDigitBedPaleMoonY.o1" "MaterialToeDigitBedPaleMoonVV.i2"
		;
connectAttr "MaterialToeDigitBedPaleMoonRadius0.o" "MaterialToeDigitBedPaleMoonRadius.i1[0]"
		;
connectAttr "MaterialToeDigitBedPaleMoonRadius1.o" "MaterialToeDigitBedPaleMoonRadius.i1[1]"
		;
connectAttr "MaterialToeDigitBedPaleMoonUU.o" "MaterialToeDigitBedPaleMoonRadius0.i1"
		;
connectAttr "MaterialToeDigitBedPaleMoonVV.o" "MaterialToeDigitBedPaleMoonRadius1.i1"
		;
connectAttr "MaterialToeDigitBedLunulaHalf0.o" "MaterialToeDigitBedLunulaHalf.i1[0]"
		;
connectAttr "MaterialToeDigitBedPaleMoonRadius.o1" "MaterialToeDigitBedLunulaHalf0.i1"
		;
connectAttr "MaterialToeDigitBedLunulaHalf.o1" "MaterialToeDigitBedLunulaLimit.ipr"
		;
connectAttr "MaterialToeDigitBedLunulaLimit.opr" "MaterialToeDigitBedLunula.v";
connectAttr "MaterialToeDigitBedDistal.o1" "MaterialToeDigitBedJoinLimit.ipr";
connectAttr "MaterialToeDigitBedJoinLimit.opr" "MaterialToeDigitBedJoin.v";
connectAttr "MaterialToeDigitBedNarrowPinkMatrix.o" "MaterialToeDigitBedNarrowPink.uv"
		;
connectAttr "MaterialToeDigitBedNarrowPinkMatrix.ofs" "MaterialToeDigitBedNarrowPink.fs"
		;
connectAttr "MaterialToeDigitBedDermalRed0.o" "MaterialToeDigitBedDermalRed.i1[0]"
		;
connectAttr "MaterialToeDigitBedDermalRed1.o" "MaterialToeDigitBedDermalRed.i1[1]"
		;
connectAttr "MaterialToeDigitBedDermalRed2.o" "MaterialToeDigitBedDermalRed.i1[2]"
		;
connectAttr "MaterialToeDigitBedDermalRed3.o" "MaterialToeDigitBedDermalRed.i1[3]"
		;
connectAttr "MaterialToeDigitBedDermalRed4.o" "MaterialToeDigitBedDermalRed.i1[4]"
		;
connectAttr "MaterialToeDigitBedNarrowPink.ocr" "MaterialToeDigitBedDermalRed0.i1"
		;
connectAttr "MaterialToeDigitBedVascular.ocr" "MaterialToeDigitBedDermalRed1.i1"
		;
connectAttr "MaterialToeDigitBedLunula.ocr" "MaterialToeDigitBedDermalRed2.i1";
connectAttr "MaterialToeDigitBedLay.ocr" "MaterialToeDigitBedDermalRed3.i1";
connectAttr "MaterialToeDigitBedJoin.ocr" "MaterialToeDigitBedDermalRed4.i1";
connectAttr "MaterialToeDigitBedSoftBed0.o" "MaterialToeDigitBedSoftBed.i1[0]";
connectAttr "MaterialToeDigitBedSoftBed1.o" "MaterialToeDigitBedSoftBed.i1[1]";
connectAttr "MaterialToeDigitBedSoftBed2.o" "MaterialToeDigitBedSoftBed.i1[2]";
connectAttr "MaterialToeDigitBedLongFlutes.ocr" "MaterialToeDigitBedSoftBed0.i1"
		;
connectAttr "MaterialToeDigitBedLay.ocr" "MaterialToeDigitBedSoftBed1.i1";
connectAttr "MaterialToeDigitBedVascular.ocr" "MaterialToeDigitBedSoftBed2.i1";
connectAttr "MaterialToeDigitBedNap0.o" "MaterialToeDigitBedNap.i1[0]";
connectAttr "MaterialToeDigitBedNap1.o" "MaterialToeDigitBedNap.i1[1]";
connectAttr "MaterialToeDigitBedNarrowPink.ocr" "MaterialToeDigitBedNap0.i1";
connectAttr "MaterialToeDigitBedCorneum.ocr" "MaterialToeDigitBedNap1.i1";
connectAttr "MaterialToeDigitBedDermalRed.o1" "MaterialToeDigitBedColourInputLimit.ipr"
		;
connectAttr "MaterialToeDigitBedSoftBed.o1" "MaterialToeDigitBedReliefInputLimit.ipr"
		;
connectAttr "MaterialToeDigitBedNap.o1" "MaterialToeDigitBedFinishInputLimit.ipr"
		;
connectAttr "MaterialToeDigitBedColourInputLimit.opr" "MaterialToeDigitBedBody.v"
		;
connectAttr "MaterialToeDigitBedFinishInputLimit.opr" "MaterialToeDigitBedFinish.v"
		;
connectAttr "MaterialToeDigitBedReliefInputLimit.opr" "MaterialToeDigitBedFieldSection.v"
		;
connectAttr "MaterialToeDigitBedBody.oc" "MaterialToeDigitBed.base_color";
connectAttr "MaterialToeDigitBedFinish.ocr" "MaterialToeDigitBed.specular_roughness"
		;
connectAttr "MaterialToeDigitBedImpression.o" "MaterialToeDigitBed.n";
connectAttr "MaterialToeDigitBedBody.oc" "MaterialToeDigitBed.subsurface_color";
connectAttr "MaterialToeDigitBedOccupied.oc" "MaterialToeDigitBed.opacity";
connectAttr "MaterialToeDigitBedFieldSection.ocr" "MaterialToeDigitBedImpression.bv"
		;
connectAttr "MaterialToeDigitBed.out" "MaterialToeDigitBedCasting.ss";
connectAttr "MaterialToeDigitBedCouponShape.iog" "MaterialToeDigitBedCasting.dsm"
		 -na;
connectAttr "MaterialToeDigitBedCasting.msg" "materialInfo5.sg";
connectAttr "polyCube5.out" "polyBevel5.ip";
connectAttr "MaterialToeDigitBedCouponShape.wm" "polyBevel5.mp";
connectAttr "MaterialToeDigitBedFieldSection.ocr" "MaterialToeDigitBedRead.i1x";
connectAttr "MaterialToeDigitBedFinish.ocr" "MaterialToeDigitBedRead.i1y";
connectAttr "MaterialToeDigitBedOccupied.ocr" "MaterialToeDigitBedRead.i1z";
connectAttr "MaterialToeDigitPlateBreadthFrame.o" "MaterialToeDigitPlateBreadth.uv"
		;
connectAttr "MaterialToeDigitPlateBreadthFrame.ofs" "MaterialToeDigitPlateBreadth.fs"
		;
connectAttr "MaterialToeDigitPlateLengthFrame.o" "MaterialToeDigitPlateLength.uv"
		;
connectAttr "MaterialToeDigitPlateLengthFrame.ofs" "MaterialToeDigitPlateLength.fs"
		;
connectAttr "MaterialToeDigitPlateVascularMatrix.o" "MaterialToeDigitPlateVascular.uv"
		;
connectAttr "MaterialToeDigitPlateVascularMatrix.ofs" "MaterialToeDigitPlateVascular.fs"
		;
connectAttr "MaterialToeDigitPlateBasalMelaninMatrix.o" "MaterialToeDigitPlateBasalMelanin.uv"
		;
connectAttr "MaterialToeDigitPlateBasalMelaninMatrix.ofs" "MaterialToeDigitPlateBasalMelanin.fs"
		;
connectAttr "MaterialToeDigitPlateDriftTensionMatrix.o" "MaterialToeDigitPlateDriftTension.uv"
		;
connectAttr "MaterialToeDigitPlateDriftTensionMatrix.ofs" "MaterialToeDigitPlateDriftTension.fs"
		;
connectAttr "MaterialToeDigitPlateCorneumMatrix.o" "MaterialToeDigitPlateCorneum.uv"
		;
connectAttr "MaterialToeDigitPlateCorneumMatrix.ofs" "MaterialToeDigitPlateCorneum.fs"
		;
connectAttr "MaterialToeDigitPlateLayMatrix.o" "MaterialToeDigitPlateLay.uv";
connectAttr "MaterialToeDigitPlateLayMatrix.ofs" "MaterialToeDigitPlateLay.fs";
connectAttr "MaterialToeDigitPlateArch0.o" "MaterialToeDigitPlateArch.i1[0]";
connectAttr "MaterialToeDigitPlateBreadth.ocr" "MaterialToeDigitPlateArch0.i1";
connectAttr "MaterialToeDigitPlateArch.o1" "MaterialToeDigitPlateArchCurve.i1";
connectAttr "MaterialToeDigitPlateArch.o1" "MaterialToeDigitPlateArchCurve.i2";
connectAttr "MaterialToeDigitPlateDistal0.o" "MaterialToeDigitPlateDistal.i1[0]"
		;
connectAttr "MaterialToeDigitPlateDistal1.o" "MaterialToeDigitPlateDistal.i1[1]"
		;
connectAttr "MaterialToeDigitPlateDistal2.o" "MaterialToeDigitPlateDistal.i1[2]"
		;
connectAttr "MaterialToeDigitPlateLength.ocr" "MaterialToeDigitPlateDistal0.i1";
connectAttr "MaterialToeDigitPlateArchCurve.o" "MaterialToeDigitPlateDistal1.i1"
		;
connectAttr "MaterialToeDigitPlateDriftTension.ocr" "MaterialToeDigitPlateDistal2.i1"
		;
connectAttr "MaterialToeDigitPlatePlateGrowth0.o" "MaterialToeDigitPlatePlateGrowth.i1[0]"
		;
connectAttr "MaterialToeDigitPlatePlateGrowth1.o" "MaterialToeDigitPlatePlateGrowth.i1[1]"
		;
connectAttr "MaterialToeDigitPlatePlateGrowth2.o" "MaterialToeDigitPlatePlateGrowth.i1[2]"
		;
connectAttr "MaterialToeDigitPlateBreadth.ocr" "MaterialToeDigitPlatePlateGrowth0.i1"
		;
connectAttr "MaterialToeDigitPlateDriftTension.ocr" "MaterialToeDigitPlatePlateGrowth1.i1"
		;
connectAttr "MaterialToeDigitPlateBasalMelanin.ocr" "MaterialToeDigitPlatePlateGrowth2.i1"
		;
connectAttr "MaterialToeDigitPlatePlateGrowth.o1" "MaterialToeDigitPlateLongFlutesLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateLongFlutesLimit.opr" "MaterialToeDigitPlateLongFlutes.v"
		;
connectAttr "MaterialToeDigitPlateArchCurve.o" "MaterialToeDigitPlateCornerCut.i1"
		;
connectAttr "MaterialToeDigitPlateArchCurve.o" "MaterialToeDigitPlateCornerCut.i2"
		;
connectAttr "MaterialToeDigitPlateRising0.o" "MaterialToeDigitPlateRising.i1[0]"
		;
connectAttr "MaterialToeDigitPlateLength.ocr" "MaterialToeDigitPlateRising0.i1";
connectAttr "MaterialToeDigitPlateRising.o1" "MaterialToeDigitPlateShoulder.i1";
connectAttr "MaterialToeDigitPlateRising.o1" "MaterialToeDigitPlateShoulder.i2";
connectAttr "MaterialToeDigitPlateShape0.o" "MaterialToeDigitPlateShape.i1[0]";
connectAttr "MaterialToeDigitPlateShape1.o" "MaterialToeDigitPlateShape.i1[1]";
connectAttr "MaterialToeDigitPlateShape2.o" "MaterialToeDigitPlateShape.i1[2]";
connectAttr "MaterialToeDigitPlateShape3.o" "MaterialToeDigitPlateShape.i1[3]";
connectAttr "MaterialToeDigitPlateCornerCut.o" "MaterialToeDigitPlateShape0.i1";
connectAttr "MaterialToeDigitPlateShoulder.o" "MaterialToeDigitPlateShape1.i1";
connectAttr "MaterialToeDigitPlateBasalMelanin.ocr" "MaterialToeDigitPlateShape2.i1"
		;
connectAttr "MaterialToeDigitPlateDriftTension.ocr" "MaterialToeDigitPlateShape3.i1"
		;
connectAttr "MaterialToeDigitPlatePerimeterHalf0.o" "MaterialToeDigitPlatePerimeterHalf.i1[0]"
		;
connectAttr "MaterialToeDigitPlateShape.o1" "MaterialToeDigitPlatePerimeterHalf0.i1"
		;
connectAttr "MaterialToeDigitPlatePerimeterHalf.o1" "MaterialToeDigitPlatePerimeterLimit.ipr"
		;
connectAttr "MaterialToeDigitPlatePerimeterLimit.opr" "MaterialToeDigitPlatePerimeter.v"
		;
connectAttr "MaterialToeDigitPlateDistal.o1" "MaterialToeDigitPlateEndBedLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateEndBedLimit.opr" "MaterialToeDigitPlateEndBed.v"
		;
connectAttr "MaterialToeDigitPlatePerimeter.ocr" "MaterialToeDigitPlateOccupiedLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateOccupiedLimit.opr" "MaterialToeDigitPlateOccupied.v"
		;
connectAttr "MaterialToeDigitPlatePaleMoonX0.o" "MaterialToeDigitPlatePaleMoonX.i1[0]"
		;
connectAttr "MaterialToeDigitPlatePaleMoonX1.o" "MaterialToeDigitPlatePaleMoonX.i1[1]"
		;
connectAttr "MaterialToeDigitPlateBreadth.ocr" "MaterialToeDigitPlatePaleMoonX0.i1"
		;
connectAttr "MaterialToeDigitPlateLength.ocr" "MaterialToeDigitPlatePaleMoonX1.i1"
		;
connectAttr "MaterialToeDigitPlatePaleMoonY0.o" "MaterialToeDigitPlatePaleMoonY.i1[0]"
		;
connectAttr "MaterialToeDigitPlatePaleMoonY1.o" "MaterialToeDigitPlatePaleMoonY.i1[1]"
		;
connectAttr "MaterialToeDigitPlateBreadth.ocr" "MaterialToeDigitPlatePaleMoonY0.i1"
		;
connectAttr "MaterialToeDigitPlateLength.ocr" "MaterialToeDigitPlatePaleMoonY1.i1"
		;
connectAttr "MaterialToeDigitPlatePaleMoonX.o1" "MaterialToeDigitPlatePaleMoonUU.i1"
		;
connectAttr "MaterialToeDigitPlatePaleMoonX.o1" "MaterialToeDigitPlatePaleMoonUU.i2"
		;
connectAttr "MaterialToeDigitPlatePaleMoonY.o1" "MaterialToeDigitPlatePaleMoonVV.i1"
		;
connectAttr "MaterialToeDigitPlatePaleMoonY.o1" "MaterialToeDigitPlatePaleMoonVV.i2"
		;
connectAttr "MaterialToeDigitPlatePaleMoonRadius0.o" "MaterialToeDigitPlatePaleMoonRadius.i1[0]"
		;
connectAttr "MaterialToeDigitPlatePaleMoonRadius1.o" "MaterialToeDigitPlatePaleMoonRadius.i1[1]"
		;
connectAttr "MaterialToeDigitPlatePaleMoonUU.o" "MaterialToeDigitPlatePaleMoonRadius0.i1"
		;
connectAttr "MaterialToeDigitPlatePaleMoonVV.o" "MaterialToeDigitPlatePaleMoonRadius1.i1"
		;
connectAttr "MaterialToeDigitPlateLunulaHalf0.o" "MaterialToeDigitPlateLunulaHalf.i1[0]"
		;
connectAttr "MaterialToeDigitPlatePaleMoonRadius.o1" "MaterialToeDigitPlateLunulaHalf0.i1"
		;
connectAttr "MaterialToeDigitPlateLunulaHalf.o1" "MaterialToeDigitPlateLunulaLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateLunulaLimit.opr" "MaterialToeDigitPlateLunula.v"
		;
connectAttr "MaterialToeDigitPlateDistal.o1" "MaterialToeDigitPlateJoinLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateJoinLimit.opr" "MaterialToeDigitPlateJoin.v";
connectAttr "MaterialToeDigitPlateJoin.ocr" "MaterialToeDigitPlateClipped.i1";
connectAttr "MaterialToeDigitPlateCorneum.ocr" "MaterialToeDigitPlateClipped.i2"
		;
connectAttr "MaterialToeDigitPlateMilk0.o" "MaterialToeDigitPlateMilk.i1[0]";
connectAttr "MaterialToeDigitPlateMilk1.o" "MaterialToeDigitPlateMilk.i1[1]";
connectAttr "MaterialToeDigitPlateMilk2.o" "MaterialToeDigitPlateMilk.i1[2]";
connectAttr "MaterialToeDigitPlateMilk3.o" "MaterialToeDigitPlateMilk.i1[3]";
connectAttr "MaterialToeDigitPlateLongFlutes.ocr" "MaterialToeDigitPlateMilk0.i1"
		;
connectAttr "MaterialToeDigitPlateDriftTension.ocr" "MaterialToeDigitPlateMilk1.i1"
		;
connectAttr "MaterialToeDigitPlateLay.ocr" "MaterialToeDigitPlateMilk2.i1";
connectAttr "MaterialToeDigitPlateCorneum.ocr" "MaterialToeDigitPlateMilk3.i1";
connectAttr "MaterialToeDigitPlateArc0.o" "MaterialToeDigitPlateArc.i1[0]";
connectAttr "MaterialToeDigitPlateArc1.o" "MaterialToeDigitPlateArc.i1[1]";
connectAttr "MaterialToeDigitPlateArc2.o" "MaterialToeDigitPlateArc.i1[2]";
connectAttr "MaterialToeDigitPlateArc3.o" "MaterialToeDigitPlateArc.i1[3]";
connectAttr "MaterialToeDigitPlateArchCurve.o" "MaterialToeDigitPlateArc0.i1";
connectAttr "MaterialToeDigitPlateLongFlutes.ocr" "MaterialToeDigitPlateArc1.i1"
		;
connectAttr "MaterialToeDigitPlateLay.ocr" "MaterialToeDigitPlateArc2.i1";
connectAttr "MaterialToeDigitPlateClipped.o" "MaterialToeDigitPlateArc3.i1";
connectAttr "MaterialToeDigitPlatePolished0.o" "MaterialToeDigitPlatePolished.i1[0]"
		;
connectAttr "MaterialToeDigitPlatePolished1.o" "MaterialToeDigitPlatePolished.i1[1]"
		;
connectAttr "MaterialToeDigitPlatePolished2.o" "MaterialToeDigitPlatePolished.i1[2]"
		;
connectAttr "MaterialToeDigitPlatePolished3.o" "MaterialToeDigitPlatePolished.i1[3]"
		;
connectAttr "MaterialToeDigitPlateLongFlutes.ocr" "MaterialToeDigitPlatePolished0.i1"
		;
connectAttr "MaterialToeDigitPlateClipped.o" "MaterialToeDigitPlatePolished1.i1"
		;
connectAttr "MaterialToeDigitPlateLay.ocr" "MaterialToeDigitPlatePolished2.i1";
connectAttr "MaterialToeDigitPlateBasalMelanin.ocr" "MaterialToeDigitPlatePolished3.i1"
		;
connectAttr "MaterialToeDigitPlateMilk.o1" "MaterialToeDigitPlateColourInputLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateArc.o1" "MaterialToeDigitPlateReliefInputLimit.ipr"
		;
connectAttr "MaterialToeDigitPlatePolished.o1" "MaterialToeDigitPlateFinishInputLimit.ipr"
		;
connectAttr "MaterialToeDigitPlateColourInputLimit.opr" "MaterialToeDigitPlateBody.v"
		;
connectAttr "MaterialToeDigitPlateFinishInputLimit.opr" "MaterialToeDigitPlateFinish.v"
		;
connectAttr "MaterialToeDigitPlateReliefInputLimit.opr" "MaterialToeDigitPlateFieldSection.v"
		;
connectAttr "MaterialToeDigitPlateBody.oc" "MaterialToeDigitPlate.base_color";
connectAttr "MaterialToeDigitPlateFinish.ocr" "MaterialToeDigitPlate.specular_roughness"
		;
connectAttr "MaterialToeDigitPlateImpression.o" "MaterialToeDigitPlate.n";
connectAttr "MaterialToeDigitPlateBody.oc" "MaterialToeDigitPlate.subsurface_color"
		;
connectAttr "MaterialToeDigitPlateBody.oc" "MaterialToeDigitPlate.transmission_color"
		;
connectAttr "MaterialToeDigitPlateOccupied.oc" "MaterialToeDigitPlate.opacity";
connectAttr "MaterialToeDigitPlateFieldSection.ocr" "MaterialToeDigitPlateImpression.bv"
		;
connectAttr "MaterialToeDigitPlate.out" "MaterialToeDigitPlateCasting.ss";
connectAttr "MaterialToeDigitPlateCouponShape.iog" "MaterialToeDigitPlateCasting.dsm"
		 -na;
connectAttr "MaterialToeDigitPlateCasting.msg" "materialInfo6.sg";
connectAttr "polyCube6.out" "polyBevel6.ip";
connectAttr "MaterialToeDigitPlateCouponShape.wm" "polyBevel6.mp";
connectAttr "MaterialToeDigitPlateFieldSection.ocr" "MaterialToeDigitPlateRead.i1x"
		;
connectAttr "MaterialToeDigitPlateFinish.ocr" "MaterialToeDigitPlateRead.i1y";
connectAttr "MaterialToeDigitPlateOccupied.ocr" "MaterialToeDigitPlateRead.i1z";
connectAttr "MaterialDigitBedCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialDigitPlateCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSmallDigitBedCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSmallDigitPlateCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialToeDigitBedCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialToeDigitPlateCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialDigitBed.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialDigitPlate.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSmallDigitBed.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSmallDigitPlate.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialToeDigitBed.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialToeDigitPlate.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialDigitBedBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedVascularMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitBedBasalMelaninMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedDriftTensionMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedCorneumMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedLayMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedArch.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedArch0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedArchCurve.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDistal.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDistal0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDistal1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDistal2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPlateGrowth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedPlateGrowth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedPlateGrowth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedPlateGrowth2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedLongFlutesLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedCornerCut.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedRising.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedRising0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedShoulder.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedShape.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedShape0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedShape1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedShape2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedShape3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPerimeterHalf.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedPerimeterHalf0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitBedPerimeterLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitBedEndBedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedBedEnd.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedOccupiedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedPaleMoonX.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonX0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonX1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonY.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonY0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonY1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonUU.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonVV.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedPaleMoonRadius.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitBedPaleMoonRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedPaleMoonRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedLunulaHalf.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedLunulaHalf0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedLunulaLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitBedJoinLimit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedNarrowPinkMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedDermalRed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDermalRed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDermalRed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDermalRed2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDermalRed3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedDermalRed4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedSoftBed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedSoftBed0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedSoftBed1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedSoftBed2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedNap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedNap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedNap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitBedImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitBedRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitPlateLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateVascularMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateBasalMelaninMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateDriftTensionMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateCorneumMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateLayMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateArch.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArch0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArchCurve.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateDistal.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateDistal0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateDistal1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateDistal2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlatePlateGrowth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePlateGrowth0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitPlatePlateGrowth1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitPlatePlateGrowth2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialDigitPlateLongFlutesLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateCornerCut.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateRising.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateRising0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateShoulder.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateShape.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateShape0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateShape1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateShape2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateShape3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlatePerimeterHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlatePerimeterHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlatePerimeterLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateEndBedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlatePaleMoonX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonX0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonX1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonY0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonY1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonUU.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonVV.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePaleMoonRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlatePaleMoonRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlatePaleMoonRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateLunulaHalf.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateLunulaHalf0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateLunulaLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateJoinLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateClipped.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateMilk.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateMilk0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateMilk1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateMilk2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateMilk3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArc.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArc0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArc1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArc2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlateArc3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlatePolished.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialDigitPlatePolished0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePolished1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePolished2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlatePolished3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialDigitPlateImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialDigitPlateRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedVascularMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedBasalMelaninMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedDriftTensionMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedCorneumMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedLayMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedArch.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedArch0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedArchCurve.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedDistal.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedDistal0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedDistal1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedDistal2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedPlateGrowth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPlateGrowth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPlateGrowth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPlateGrowth2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedLongFlutesLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedCornerCut.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedRising.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedRising0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedShoulder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedShape.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedShape0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedShape1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedShape2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedShape3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedPerimeterHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPerimeterHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPerimeterLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedEndBedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedBedEnd.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonX.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedPaleMoonX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonY.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedPaleMoonY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedPaleMoonRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedLunulaHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedLunulaHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedLunulaLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedJoinLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedNarrowPinkMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedDermalRed.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitBedDermalRed0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedDermalRed1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedDermalRed2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedDermalRed3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedDermalRed4.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedSoftBed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedSoftBed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedSoftBed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedSoftBed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitBedNap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedNap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedNap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitBedColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitBedRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitPlateBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateVascularMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateBasalMelaninMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateDriftTensionMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateCorneumMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateLayMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateArch.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateArch0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateArchCurve.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateDistal.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateDistal0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitPlateDistal1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitPlateDistal2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitPlatePlateGrowth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePlateGrowth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePlateGrowth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePlateGrowth2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateLongFlutesLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateCornerCut.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateRising.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateRising0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitPlateShoulder.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateShape.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateShape0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateShape1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateShape2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateShape3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlatePerimeterHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePerimeterHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePerimeterLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateEndBedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePaleMoonRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateLunulaHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateLunulaHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateLunulaLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateJoinLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateClipped.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSmallDigitPlateMilk.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateMilk0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateMilk1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateMilk2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateMilk3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateArc.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSmallDigitPlateArc0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateArc1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateArc2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlateArc3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSmallDigitPlatePolished.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePolished0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePolished1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePolished2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlatePolished3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSmallDigitPlateRead.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitBedVascularMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedBasalMelaninMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedDriftTensionMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedCorneumMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedLayMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedArch.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedArch0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedArchCurve.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedDistal.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedDistal0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedDistal1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedDistal2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedPlateGrowth.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitBedPlateGrowth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPlateGrowth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPlateGrowth2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedLongFlutesLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedCornerCut.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedRising.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedRising0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedShoulder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedShape.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedShape0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedShape1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedShape2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedShape3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedPerimeterHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPerimeterHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPerimeterLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedEndBedLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitBedBedEnd.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPaleMoonX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonX0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonX1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonY0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonY1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonUU.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonVV.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedPaleMoonRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPaleMoonRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedPaleMoonRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedLunulaHalf.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedLunulaHalf0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitBedLunulaLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitBedJoinLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedNarrowPinkMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedDermalRed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedDermalRed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedDermalRed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedDermalRed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedDermalRed3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedDermalRed4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedSoftBed.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedSoftBed0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedSoftBed1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedSoftBed2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedNap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedNap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedNap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitBedColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitBedImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitBedRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateVascularMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateBasalMelaninMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateDriftTensionMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateCorneumMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateLayMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlateArch.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArch0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArchCurve.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlateDistal.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateDistal0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateDistal1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateDistal2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlatePlateGrowth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePlateGrowth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePlateGrowth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePlateGrowth2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateLongFlutesLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateCornerCut.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlateRising.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateRising0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateShoulder.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateShape.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateShape0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateShape1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateShape2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateShape3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlatePerimeterHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePerimeterHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePerimeterLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateEndBedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonX.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlatePaleMoonX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonY.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlatePaleMoonY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlatePaleMoonRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateLunulaHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateLunulaHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateLunulaLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateJoinLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlateClipped.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlateMilk.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateMilk0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateMilk1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateMilk2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateMilk3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArc.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArc0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArc1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArc2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlateArc3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialToeDigitPlatePolished.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialToeDigitPlatePolished0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlatePolished1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlatePolished2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlatePolished3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialToeDigitPlateColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialToeDigitPlateRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "MaterialDigitBedBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedVascular.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedBasalMelanin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedDriftTension.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedCorneum.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedLay.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedLongFlutes.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedPerimeter.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedEndBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedLunula.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedNarrowPink.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitBedFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateVascular.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateBasalMelanin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateDriftTension.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateCorneum.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateLay.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateLongFlutes.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlatePerimeter.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateEndBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateLunula.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialDigitPlateFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedVascular.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedBasalMelanin.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSmallDigitBedDriftTension.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSmallDigitBedCorneum.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedLay.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedLongFlutes.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedPerimeter.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedEndBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedLunula.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedNarrowPink.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitBedFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSmallDigitPlateBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateVascular.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateBasalMelanin.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialSmallDigitPlateDriftTension.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialSmallDigitPlateCorneum.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateLay.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateLongFlutes.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSmallDigitPlatePerimeter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSmallDigitPlateEndBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateLunula.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSmallDigitPlateFieldSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "MaterialToeDigitBedBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedVascular.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedBasalMelanin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedDriftTension.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedCorneum.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedLay.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedLongFlutes.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedPerimeter.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedEndBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedLunula.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedNarrowPink.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitBedFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateVascular.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateBasalMelanin.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialToeDigitPlateDriftTension.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialToeDigitPlateCorneum.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateLay.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateLongFlutes.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlatePerimeter.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateEndBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateLunula.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateJoin.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialToeDigitPlateFieldSection.msg" ":defaultTextureList1.tx" -na
		;
// End of NailUnit.ma
