//Maya ASCII 2027ff03 scene
//Name: Damp.ma
//Last modified: Wed, Dec 16, 2026 10:28:13 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "0E143613-3E4B-E219-E9B1-08A75BDE71C6";
createNode transform -s -n "persp";
	rename -uid "DF261B1E-8C4B-0173-0B6A-94AFA08DF9C2";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "44F0DAD1-E348-E9D5-FD9C-DBB6894C4F89";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "A9B00341-0443-2E57-7478-D9A210293BE2";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "BDDD5FBD-7648-6BF1-3459-9AAFECEF898D";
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
	rename -uid "75554A28-A147-9106-986E-C78CA967CE25";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "9E344541-F243-0803-3F69-51B5C19FF0B2";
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
	rename -uid "D161502E-BA4F-13DC-ED34-2E8CC6CB0D12";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "9310BAD0-F449-BAC0-C0F6-B390F873B3D3";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "MaterialSleeperThreadsCoupon";
	rename -uid "1A812C41-FF47-393C-53E2-9BB52E2DE362";
	setAttr ".t" -type "double3" 0 -1.903 0 ;
createNode mesh -n "MaterialSleeperThreadsCouponShape" -p "MaterialSleeperThreadsCoupon";
	rename -uid "ACED5865-ED43-5201-432D-658CC5B81C61";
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
createNode transform -n "MaterialJointCordsCoupon";
	rename -uid "8555196E-3B40-78DC-CDFF-E4B8C006D0A9";
	setAttr ".t" -type "double3" 95 -0.70400000000000007 0 ;
createNode mesh -n "MaterialJointCordsCouponShape" -p "MaterialJointCordsCoupon";
	rename -uid "E5398997-2647-62ED-01FA-F888FD8928D3";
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
createNode transform -n "MaterialArchFanCoupon";
	rename -uid "C5116F11-4147-328D-2CCC-47AF4C616034";
	setAttr ".t" -type "double3" 190 -0.924 0 ;
createNode mesh -n "MaterialArchFanCouponShape" -p "MaterialArchFanCoupon";
	rename -uid "73964D2E-5744-EB7B-99EF-848CEB183498";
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
createNode transform -n "MaterialBehindSkirtingCoupon";
	rename -uid "D1BCC9D0-4B49-4A04-9312-D5A0CC3E7ADD";
	setAttr ".t" -type "double3" 285 -1.4080000000000001 0 ;
createNode mesh -n "MaterialBehindSkirtingCouponShape" -p "MaterialBehindSkirtingCoupon";
	rename -uid "3AC2E8FA-1945-BE18-6DC2-D697041FDB16";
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
createNode transform -n "MaterialRustPlateCoupon";
	rename -uid "DCF1DFEA-C343-326F-4238-89A3C6ADA48C";
	setAttr ".t" -type "double3" 380 -1.5619999999999998 0 ;
createNode mesh -n "MaterialRustPlateCouponShape" -p "MaterialRustPlateCoupon";
	rename -uid "4C67FF60-E941-0745-D45E-27818DF28C84";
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
createNode transform -n "MaterialLedgerMouldCoupon";
	rename -uid "BA824A2A-A84C-FBFF-AEEB-DDAEA37743D9";
	setAttr ".t" -type "double3" 475 -0.506 0 ;
createNode mesh -n "MaterialLedgerMouldCouponShape" -p "MaterialLedgerMouldCoupon";
	rename -uid "EBD59B91-184A-B227-A833-60AC45D06C29";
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
createNode transform -n "MaterialStairBloomCoupon";
	rename -uid "CE454AC0-2845-8D95-1019-EEA036D2E512";
	setAttr ".t" -type "double3" 0 -1.309 58 ;
createNode mesh -n "MaterialStairBloomCouponShape" -p "MaterialStairBloomCoupon";
	rename -uid "ADD6D404-6E45-FB14-4920-94A445D08D1B";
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
createNode transform -n "MaterialHollandFleckCoupon";
	rename -uid "9C926D7E-6B48-331E-F34F-1F84DF27B229";
	setAttr ".t" -type "double3" 95 -0.836 58 ;
createNode mesh -n "MaterialHollandFleckCouponShape" -p "MaterialHollandFleckCoupon";
	rename -uid "7BAD5843-C14F-B4A9-88B8-258772047EFD";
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
createNode transform -n "MaterialSackTuftCoupon";
	rename -uid "97448C56-D344-44ED-2EDE-E9A3662CBD86";
	setAttr ".t" -type "double3" 190 -1.0230000000000001 58 ;
createNode mesh -n "MaterialSackTuftCouponShape" -p "MaterialSackTuftCoupon";
	rename -uid "54F2682D-E047-4191-2F21-01824F81549B";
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
createNode transform -n "MaterialHarnessBloomCoupon";
	rename -uid "8D9EF969-9A45-F32F-7030-78ACDAD661FC";
	setAttr ".t" -type "double3" 285 -0.792 58 ;
createNode mesh -n "MaterialHarnessBloomCouponShape" -p "MaterialHarnessBloomCoupon";
	rename -uid "13DAFFF0-9949-E5B2-5493-53A606658B7F";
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
createNode transform -n "MaterialHarnessSpewCoupon";
	rename -uid "A2A6ACAD-6C44-9CB0-2A6F-3385E7D40515";
	setAttr ".t" -type "double3" 380 -0.792 58 ;
createNode mesh -n "MaterialHarnessSpewCouponShape" -p "MaterialHarnessSpewCoupon";
	rename -uid "A96297F2-DF4C-3194-694F-C58F7D025C08";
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
createNode transform -n "MaterialBuffDotsCoupon";
	rename -uid "4E1C26B8-4D41-4BDE-4E09-68866797419A";
	setAttr ".t" -type "double3" 475 -1.001 58 ;
createNode mesh -n "MaterialBuffDotsCouponShape" -p "MaterialBuffDotsCoupon";
	rename -uid "DD4CF21E-3543-380B-F7E8-4CA4F4771458";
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
createNode transform -n "MaterialEndpaperStainCoupon";
	rename -uid "ED99CE15-FD4C-8057-2D23-C79C991117BE";
	setAttr ".t" -type "double3" 0 -0.96800000000000008 116 ;
createNode mesh -n "MaterialEndpaperStainCouponShape" -p "MaterialEndpaperStainCoupon";
	rename -uid "510B573D-7442-05E0-4109-8D957C67AC55";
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
createNode transform -n "MaterialScripFleckCoupon";
	rename -uid "6C915458-C34A-86F7-D378-6A81776F46E4";
	setAttr ".t" -type "double3" 95 -1.034 116 ;
createNode mesh -n "MaterialScripFleckCouponShape" -p "MaterialScripFleckCoupon";
	rename -uid "176603B6-5B44-1EEB-645D-C6A4F8261BED";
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
createNode transform -n "MaterialFlockPatchCoupon";
	rename -uid "1CA48776-DE4B-ABC8-F3A9-98A72077007F";
	setAttr ".t" -type "double3" 190 -1.8039999999999998 116 ;
createNode mesh -n "MaterialFlockPatchCouponShape" -p "MaterialFlockPatchCoupon";
	rename -uid "EFEE45FA-8440-0E9D-6B1F-15A86BB177BE";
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
	rename -uid "0EB2FD85-3C4B-F651-7AD1-2685F93186E9";
	setAttr -s 17 ".lnk";
	setAttr -s 17 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "5B4CE5BC-A947-656A-FD3C-C8870D8FB5FA";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "E47BDAEC-AC45-5FF7-1AD4-DE95125FE876";
createNode displayLayerManager -n "layerManager";
	rename -uid "02ACE9A1-7D46-F24F-67F5-6BB628266103";
createNode displayLayer -n "defaultLayer";
	rename -uid "199968B0-9E4A-A633-A146-72800635BD4D";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "DD90525A-C542-465A-14B4-A4957CD1C46E";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "60E4EE15-F74E-617C-D2F0-2E812571D821";
	setAttr ".g" yes;
createNode ramp -n "MaterialSleeperThreadsBreadth";
	rename -uid "EF13E7E0-6647-D96F-FE2B-0899E33CF608";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSleeperThreadsBreadthFrame";
	rename -uid "3CB6A745-6244-1FEF-9DAC-7A856401B19C";
createNode ramp -n "MaterialSleeperThreadsLength";
	rename -uid "47E1A922-154F-472F-CAD9-3E842CCD72DE";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSleeperThreadsLengthFrame";
	rename -uid "1D3A6894-C541-C2C7-E3EE-3A9D3C94F496";
createNode noise -n "MaterialSleeperThreadsColourCloud";
	rename -uid "1090EC9A-8847-49BE-2ACC-74B135F12CB9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSleeperThreadsColourCloudMatrix";
	rename -uid "F0232E56-3740-E26D-DEAD-2386AF77D8FC";
	setAttr ".re" -type "float2" 4 5 ;
	setAttr ".of" -type "float2" 0.70001221 0.19136047 ;
createNode noise -n "MaterialSleeperThreadsVelour";
	rename -uid "E9A94751-D14D-495B-CEA1-B098C2393541";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSleeperThreadsVelourMatrix";
	rename -uid "A51CD878-D046-86A5-18BD-4D8367ADB9B6";
	setAttr ".re" -type "float2" 21 20 ;
	setAttr ".of" -type "float2" 0.62667847 0.85551453 ;
createNode noise -n "MaterialSleeperThreadsFinalTooth";
	rename -uid "61B5FDE1-9246-949D-A5F1-D6828D94E630";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSleeperThreadsFinalToothMatrix";
	rename -uid "DA219652-814C-8DED-9144-23987739F1C1";
	setAttr ".re" -type "float2" 801 934 ;
	setAttr ".of" -type "float2" 0.8873291 0.53425598 ;
createNode plusMinusAverage -n "MaterialSleeperThreadsFold";
	rename -uid "EE2974FC-E445-0D72-DF7D-B7BD73075B86";
	setAttr -s 4 ".i1[3]"  -0.058079999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSleeperThreadsFold0";
	rename -uid "AE6FF759-FE4A-AFA8-FF83-37BDDBB6C7D6";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSleeperThreadsFold1";
	rename -uid "1BF027FF-424D-6521-50E4-14BB55CE78AE";
	setAttr ".i2" 0.095590000000000008;
createNode multDL -n "MaterialSleeperThreadsFold2";
	rename -uid "CD61C1A5-E24E-8543-A0AC-17A6715FBD21";
	setAttr ".i2" 0.02057;
createNode plusMinusAverage -n "MaterialSleeperThreadsIrregularPatchX";
	rename -uid "BE358739-1544-E092-E6A1-31AEDEC34A0F";
	setAttr -s 3 ".i1[2]"  -1.40105331;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSleeperThreadsIrregularPatchX0";
	rename -uid "DA2E4C69-0D44-3FFC-C833-1C8E731CF77E";
	setAttr ".i2" 2.394795047373079;
createNode multDL -n "MaterialSleeperThreadsIrregularPatchX1";
	rename -uid "722F356C-3448-FE77-8A02-DABFFA58D498";
	setAttr ".i2" 0.12550589027084852;
createNode plusMinusAverage -n "MaterialSleeperThreadsIrregularPatchY";
	rename -uid "A024B825-8049-1C08-A89F-D681452AC4DD";
	setAttr -s 3 ".i1[2]"  -0.6262809;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSleeperThreadsIrregularPatchY0";
	rename -uid "FA3C72BA-BA48-971B-4E8C-349C98CF0921";
	setAttr ".i2" -0.12764867376327763;
createNode multDL -n "MaterialSleeperThreadsIrregularPatchY1";
	rename -uid "DE2C4467-1945-2011-2EA9-19B391B8E3AD";
	setAttr ".i2" 2.4356817920843268;
createNode multDL -n "MaterialSleeperThreadsIrregularPatchUU";
	rename -uid "67327D8D-384F-4691-516E-38A8DC6CF4ED";
createNode multDL -n "MaterialSleeperThreadsIrregularPatchVV";
	rename -uid "53C038D0-5545-D03F-F2E3-60AE3C4BCBF1";
createNode plusMinusAverage -n "MaterialSleeperThreadsIrregularPatchRadius";
	rename -uid "425FB0B7-534E-8A27-60FF-2DA83F8F7DD5";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSleeperThreadsIrregularPatchRadius0";
	rename -uid "2E573C72-A34E-79E2-DE6C-3F84491C3045";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSleeperThreadsIrregularPatchRadius1";
	rename -uid "745D6E7F-8149-21AE-4D81-C4B40A971656";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSleeperThreadsFeather";
	rename -uid "4BB3CA10-2441-723D-1178-B2B06103DEC1";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSleeperThreadsFeather0";
	rename -uid "5AFC5DDA-8447-15D8-2BB9-1186D1716C75";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialSleeperThreadsFeather1";
	rename -uid "74581684-604B-C2FD-41C2-0FA593D2CCC1";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialSleeperThreadsFeather2";
	rename -uid "6C608929-374E-5798-D437-EBA78C574B07";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialSleeperThreadsFeather3";
	rename -uid "9C09DEF2-0B40-D1A1-8A2F-4C9E85DD8C7A";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialSleeperThreadsFuzz";
	rename -uid "A0DC2341-7649-040A-7F3E-0A8EFCC3D0AF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 52;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSleeperThreadsFuzzMatrix";
	rename -uid "81FF33A4-BA4F-0B23-D92E-E3B92C6D8F8A";
	setAttr ".re" -type "float2" 11 4 ;
	setAttr ".of" -type "float2" 0.56637573 0.54888916 ;
	setAttr ".r" 3.0000000000000004;
createNode plusMinusAverage -n "MaterialSleeperThreadsStem";
	rename -uid "8DA0BAF4-334B-D27A-7339-868C6CDD054A";
	setAttr -s 2 ".i1[1]"  -0.56999999;
createNode multDL -n "MaterialSleeperThreadsStem0";
	rename -uid "7F30610D-214F-8C9F-79A4-849DD760294A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSleeperThreadsLongFork";
	rename -uid "7F4CDD89-454B-6CFD-9684-F6B1EB0A51CE";
createNode noise -n "MaterialSleeperThreadsWander";
	rename -uid "F4DBF9F7-AB48-638A-AA41-30A1679D4F8A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSleeperThreadsWanderMatrix";
	rename -uid "4D6E2433-4E47-0E91-3B1F-DA80E3B34DE6";
	setAttr ".re" -type "float2" 21 11 ;
	setAttr ".of" -type "float2" 0.87573242 0.036148071 ;
createNode plusMinusAverage -n "MaterialSleeperThreadsCordAxis";
	rename -uid "6D1B274F-2645-325A-5B19-2EB8957FD310";
	setAttr -s 4 ".i1[3]"  0.48800001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSleeperThreadsCordAxis0";
	rename -uid "23513C05-1649-7E04-FCFC-6A8858AF9AC3";
	setAttr ".i2" 1.61;
createNode multDL -n "MaterialSleeperThreadsCordAxis1";
	rename -uid "9F1D3493-CA43-82CA-375D-C9ACDC43B24D";
	setAttr ".i2" -1.08;
createNode multDL -n "MaterialSleeperThreadsCordAxis2";
	rename -uid "155D39AB-9B4A-4D6A-B0BD-45AD68236FFA";
	setAttr ".i2" 0.019;
createNode clamp -n "MaterialSleeperThreadsThickCordsLimit";
	rename -uid "DC7AEBBE-AB4C-345F-0F87-C7868989E550";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSleeperThreadsThickCords";
	rename -uid "79A526E9-2D44-A5DB-7334-0ABC1834AD63";
	setAttr ".in" 2;
	setAttr -s 67 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.025519236922264099;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.031442824751138687;
	setAttr ".cel[2].ec" -type "float3" 0.5909422 0.5909422 0.5909422 ;
	setAttr ".cel[3].ep" 0.033673789352178574;
	setAttr ".cel[3].ec" -type "float3" 0.78792292 0.78792292 0.78792292 ;
	setAttr ".cel[4].ep" 0.036289401352405548;
	setAttr ".cel[4].ec" -type "float3" 0.50427067 0.50427067 0.50427067 ;
	setAttr ".cel[5].ep" 0.042674567550420761;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.098502136766910553;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.10441678017377853;
	setAttr ".cel[7].ec" -type "float3" 0.6881575 0.6881575 0.6881575 ;
	setAttr ".cel[8].ep" 0.10664437711238861;
	setAttr ".cel[8].ec" -type "float3" 0.91754335 0.91754335 0.91754335 ;
	setAttr ".cel[9].ep" 0.10925603657960892;
	setAttr ".cel[9].ec" -type "float3" 0.58722776 0.58722776 0.58722776 ;
	setAttr ".cel[10].ep" 0.11563156545162201;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.17397677898406982;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.17920213937759399;
	setAttr ".cel[12].ec" -type "float3" 0.60276937 0.60276937 0.60276937 ;
	setAttr ".cel[13].ep" 0.18117012083530426;
	setAttr ".cel[13].ec" -type "float3" 0.80369252 0.80369252 0.80369252 ;
	setAttr ".cel[14].ep" 0.18347743153572083;
	setAttr ".cel[14].ec" -type "float3" 0.51436323 0.51436323 0.51436323 ;
	setAttr ".cel[15].ep" 0.18910995125770569;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.26345297694206238;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.26875501871109009;
	setAttr ".cel[17].ec" -type "float3" 0.64544469 0.64544469 0.64544469 ;
	setAttr ".cel[18].ep" 0.27075189352035522;
	setAttr ".cel[18].ec" -type "float3" 0.86059296 0.86059296 0.86059296 ;
	setAttr ".cel[19].ep" 0.27309304475784302;
	setAttr ".cel[19].ec" -type "float3" 0.55077946 0.55077946 0.55077946 ;
	setAttr ".cel[20].ep" 0.27880823612213135;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.34512913227081299;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.35113012790679932;
	setAttr ".cel[22].ec" -type "float3" 0.51975662 0.51975662 0.51975662 ;
	setAttr ".cel[23].ep" 0.35339021682739258;
	setAttr ".cel[23].ec" -type "float3" 0.69300884 0.69300884 0.69300884 ;
	setAttr ".cel[24].ep" 0.35604003071784973;
	setAttr ".cel[24].ec" -type "float3" 0.44352564 0.44352564 0.44352564 ;
	setAttr ".cel[25].ep" 0.362508624792099;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.41455626487731934;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.42127743363380432;
	setAttr ".cel[27].ec" -type "float3" 0.71430582 0.71430582 0.71430582 ;
	setAttr ".cel[28].ep" 0.423808753490448;
	setAttr ".cel[28].ec" -type "float3" 0.95240778 0.95240778 0.95240778 ;
	setAttr ".cel[29].ep" 0.42677655816078186;
	setAttr ".cel[29].ec" -type "float3" 0.609541 0.609541 0.609541 ;
	setAttr ".cel[30].ep" 0.43402144312858582;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.50376927852630615;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.50804460048675537;
	setAttr ".cel[32].ec" -type "float3" 0.58997416 0.58997416 0.58997416 ;
	setAttr ".cel[33].ep" 0.50965481996536255;
	setAttr ".cel[33].ec" -type "float3" 0.78663224 0.78663224 0.78663224 ;
	setAttr ".cel[34].ep" 0.51154261827468872;
	setAttr ".cel[34].ec" -type "float3" 0.50344461 0.50344461 0.50344461 ;
	setAttr ".cel[35].ep" 0.51615113019943237;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.57237499952316284;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.57679450511932373;
	setAttr ".cel[37].ec" -type "float3" 0.54924834 0.54924834 0.54924834 ;
	setAttr ".cel[38].ep" 0.57845902442932129;
	setAttr ".cel[38].ec" -type "float3" 0.7323311 0.7323311 0.7323311 ;
	setAttr ".cel[39].ep" 0.58041048049926758;
	setAttr ".cel[39].ec" -type "float3" 0.46869192 0.46869192 0.46869192 ;
	setAttr ".cel[40].ep" 0.58517438173294067;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.65250688791275024;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.65919160842895508;
	setAttr ".cel[42].ec" -type "float3" 0.58637506 0.58637506 0.58637506 ;
	setAttr ".cel[43].ep" 0.66170918941497803;
	setAttr ".cel[43].ec" -type "float3" 0.78183341 0.78183341 0.78183341 ;
	setAttr ".cel[44].ep" 0.66466087102890015;
	setAttr ".cel[44].ec" -type "float3" 0.50037336 0.50037336 0.50037336 ;
	setAttr ".cel[45].ep" 0.67186647653579712;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.72541677951812744;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.73256945610046387;
	setAttr ".cel[47].ec" -type "float3" 0.57299459 0.57299459 0.57299459 ;
	setAttr ".cel[48].ep" 0.73526328802108765;
	setAttr ".cel[48].ec" -type "float3" 0.76399279 0.76399279 0.76399279 ;
	setAttr ".cel[49].ep" 0.73842161893844604;
	setAttr ".cel[49].ec" -type "float3" 0.48895541 0.48895541 0.48895541 ;
	setAttr ".cel[50].ep" 0.74613165855407715;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.78984344005584717;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.79687809944152832;
	setAttr ".cel[52].ec" -type "float3" 0.60182768 0.60182768 0.60182768 ;
	setAttr ".cel[53].ep" 0.79952752590179443;
	setAttr ".cel[53].ec" -type "float3" 0.80243695 0.80243695 0.80243695 ;
	setAttr ".cel[54].ep" 0.80263370275497437;
	setAttr ".cel[54].ec" -type "float3" 0.51355964 0.51355964 0.51355964 ;
	setAttr ".cel[55].ep" 0.81021654605865479;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.87554174661636353;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.88008320331573486;
	setAttr ".cel[57].ec" -type "float3" 0.53558314 0.53558314 0.53558314 ;
	setAttr ".cel[58].ep" 0.88179361820220947;
	setAttr ".cel[58].ec" -type "float3" 0.71411085 0.71411085 0.71411085 ;
	setAttr ".cel[59].ep" 0.88379895687103271;
	setAttr ".cel[59].ec" -type "float3" 0.45703095 0.45703095 0.45703095 ;
	setAttr ".cel[60].ep" 0.88869428634643555;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.96131235361099243;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.9684174656867981;
	setAttr ".cel[62].ec" -type "float3" 0.67045462 0.67045462 0.67045462 ;
	setAttr ".cel[63].ep" 0.97109341621398926;
	setAttr ".cel[63].ec" -type "float3" 0.8939395 0.8939395 0.8939395 ;
	setAttr ".cel[64].ep" 0.97423070669174194;
	setAttr ".cel[64].ec" -type "float3" 0.57212126 0.57212126 0.57212126 ;
	setAttr ".cel[65].ep" 0.98188948631286621;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 1;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialSleeperThreadsSideForks";
	rename -uid "0681117C-664D-7C35-D48F-C8939800E90C";
	setAttr -s 4 ".i1[3]"  -0.061999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSleeperThreadsSideForks0";
	rename -uid "7F6E9659-EA40-9224-C4D1-C1A1FD56D11C";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialSleeperThreadsSideForks1";
	rename -uid "21687BDF-D944-A5E9-4E9F-AE817484AE99";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialSleeperThreadsSideForks2";
	rename -uid "EB4D1B70-464A-392E-0CF7-C1BE9239D3C2";
	setAttr ".i2" 0.021;
createNode clamp -n "MaterialSleeperThreadsFineCordsLimit";
	rename -uid "60B2BF66-C146-5E99-0EA9-9185B1328366";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSleeperThreadsFineCords";
	rename -uid "6ABE6744-4943-30E9-7BA3-DEA3D4E2FAF1";
	setAttr ".in" 2;
	setAttr -s 132 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.019541323184967041;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.021259700879454613;
	setAttr ".cel[2].ec" -type "float3" 0.569556 0.569556 0.569556 ;
	setAttr ".cel[3].ep" 0.021906880661845207;
	setAttr ".cel[3].ec" -type "float3" 0.759408 0.759408 0.759408 ;
	setAttr ".cel[4].ep" 0.022665644064545631;
	setAttr ".cel[4].ec" -type "float3" 0.48602113 0.48602113 0.48602113 ;
	setAttr ".cel[5].ep" 0.024517921730875969;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.049732040613889694;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.051377039402723312;
	setAttr ".cel[7].ec" -type "float3" 0.65097612 0.65097612 0.65097612 ;
	setAttr ".cel[8].ep" 0.051996584981679916;
	setAttr ".cel[8].ec" -type "float3" 0.86796814 0.86796814 0.86796814 ;
	setAttr ".cel[9].ep" 0.052722949534654617;
	setAttr ".cel[9].ec" -type "float3" 0.55549961 0.55549961 0.55549961 ;
	setAttr ".cel[10].ep" 0.054496131837368011;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.090238951146602631;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.09189741313457489;
	setAttr ".cel[12].ec" -type "float3" 0.61342877 0.61342877 0.61342877 ;
	setAttr ".cel[13].ep" 0.092522025108337402;
	setAttr ".cel[13].ec" -type "float3" 0.81790501 0.81790501 0.81790501 ;
	setAttr ".cel[14].ep" 0.093254335224628448;
	setAttr ".cel[14].ec" -type "float3" 0.5234592 0.5234592 0.5234592 ;
	setAttr ".cel[15].ep" 0.095042027533054352;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.13807821273803711;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.1404283195734024;
	setAttr ".cel[17].ec" -type "float3" 0.70720774 0.70720774 0.70720774 ;
	setAttr ".cel[18].ep" 0.14131341874599457;
	setAttr ".cel[18].ec" -type "float3" 0.94294369 0.94294369 0.94294369 ;
	setAttr ".cel[19].ep" 0.14235113561153412;
	setAttr ".cel[19].ec" -type "float3" 0.60348397 0.60348397 0.60348397 ;
	setAttr ".cel[20].ep" 0.14488436281681061;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.16581328213214874;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.16811096668243408;
	setAttr ".cel[22].ec" -type "float3" 0.5462634 0.5462634 0.5462634 ;
	setAttr ".cel[23].ep" 0.16897633671760559;
	setAttr ".cel[23].ec" -type "float3" 0.72835118 0.72835118 0.72835118 ;
	setAttr ".cel[24].ep" 0.1699908971786499;
	setAttr ".cel[24].ec" -type "float3" 0.46614477 0.46614477 0.46614477 ;
	setAttr ".cel[25].ep" 0.17246761918067932;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.2114463746547699;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.21301552653312683;
	setAttr ".cel[27].ec" -type "float3" 0.52441651 0.52441651 0.52441651 ;
	setAttr ".cel[28].ep" 0.21360650658607483;
	setAttr ".cel[28].ec" -type "float3" 0.69922203 0.69922203 0.69922203 ;
	setAttr ".cel[29].ep" 0.21429936587810516;
	setAttr ".cel[29].ec" -type "float3" 0.44750208 0.44750208 0.44750208 ;
	setAttr ".cel[30].ep" 0.21599078178405762;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.24356375634670258;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.24540476500988007;
	setAttr ".cel[32].ec" -type "float3" 0.70987964 0.70987964 0.70987964 ;
	setAttr ".cel[33].ep" 0.24609813094139099;
	setAttr ".cel[33].ec" -type "float3" 0.94650614 0.94650614 0.94650614 ;
	setAttr ".cel[34].ep" 0.24691104888916016;
	setAttr ".cel[34].ec" -type "float3" 0.60576391 0.60576391 0.60576391 ;
	setAttr ".cel[35].ep" 0.24889551103115082;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.28954830765724182;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.29173964262008667;
	setAttr ".cel[37].ec" -type "float3" 0.51031905 0.51031905 0.51031905 ;
	setAttr ".cel[38].ep" 0.29256495833396912;
	setAttr ".cel[38].ec" -type "float3" 0.68042547 0.68042547 0.68042547 ;
	setAttr ".cel[39].ep" 0.29353255033493042;
	setAttr ".cel[39].ec" -type "float3" 0.43547228 0.43547228 0.43547228 ;
	setAttr ".cel[40].ep" 0.29589465260505676;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.32732149958610535;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.32913947105407715;
	setAttr ".cel[42].ec" -type "float3" 0.5451048 0.5451048 0.5451048 ;
	setAttr ".cel[43].ep" 0.32982417941093445;
	setAttr ".cel[43].ec" -type "float3" 0.7268064 0.7268064 0.7268064 ;
	setAttr ".cel[44].ep" 0.33062690496444702;
	setAttr ".cel[44].ec" -type "float3" 0.46515611 0.46515611 0.46515611 ;
	setAttr ".cel[45].ep" 0.33258655667304993;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.36733600497245789;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.36894020438194275;
	setAttr ".cel[47].ec" -type "float3" 0.71931016 0.71931016 0.71931016 ;
	setAttr ".cel[48].ep" 0.3695443868637085;
	setAttr ".cel[48].ec" -type "float3" 0.95908022 0.95908022 0.95908022 ;
	setAttr ".cel[49].ep" 0.37025272846221924;
	setAttr ".cel[49].ec" -type "float3" 0.61381131 0.61381131 0.61381131 ;
	setAttr ".cel[50].ep" 0.3719819188117981;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.39574828743934631;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.39822182059288025;
	setAttr ".cel[52].ec" -type "float3" 0.70584506 0.70584506 0.70584506 ;
	setAttr ".cel[53].ep" 0.39915341138839722;
	setAttr ".cel[53].ec" -type "float3" 0.9411267 0.9411267 0.9411267 ;
	setAttr ".cel[54].ep" 0.40024563670158386;
	setAttr ".cel[54].ec" -type "float3" 0.60232109 0.60232109 0.60232109 ;
	setAttr ".cel[55].ep" 0.40291190147399902;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.43477335572242737;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.43723064661026001;
	setAttr ".cel[57].ec" -type "float3" 0.59144413 0.59144413 0.59144413 ;
	setAttr ".cel[58].ep" 0.43815609812736511;
	setAttr ".cel[58].ec" -type "float3" 0.78859222 0.78859222 0.78859222 ;
	setAttr ".cel[59].ep" 0.43924114108085632;
	setAttr ".cel[59].ec" -type "float3" 0.50469899 0.50469899 0.50469899 ;
	setAttr ".cel[60].ep" 0.44188988208770752;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.48275282979011536;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.4850790798664093;
	setAttr ".cel[62].ec" -type "float3" 0.51577556 0.51577556 0.51577556 ;
	setAttr ".cel[63].ep" 0.48595520853996277;
	setAttr ".cel[63].ec" -type "float3" 0.68770075 0.68770075 0.68770075 ;
	setAttr ".cel[64].ep" 0.48698240518569946;
	setAttr ".cel[64].ec" -type "float3" 0.44012848 0.44012848 0.44012848 ;
	setAttr ".cel[65].ep" 0.48948994278907776;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.51825779676437378;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.52075600624084473;
	setAttr ".cel[67].ec" -type "float3" 0.63453794 0.63453794 0.63453794 ;
	setAttr ".cel[68].ep" 0.52169692516326904;
	setAttr ".cel[68].ec" -type "float3" 0.84605056 0.84605056 0.84605056 ;
	setAttr ".cel[69].ep" 0.5228000283241272;
	setAttr ".cel[69].ec" -type "float3" 0.54147238 0.54147238 0.54147238 ;
	setAttr ".cel[70].ep" 0.52549290657043457;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.55172967910766602;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.55334514379501343;
	setAttr ".cel[72].ec" -type "float3" 0.69843507 0.69843507 0.69843507 ;
	setAttr ".cel[73].ep" 0.55395358800888062;
	setAttr ".cel[73].ec" -type "float3" 0.93124676 0.93124676 0.93124676 ;
	setAttr ".cel[74].ep" 0.55466693639755249;
	setAttr ".cel[74].ec" -type "float3" 0.59599793 0.59599793 0.59599793 ;
	setAttr ".cel[75].ep" 0.55640828609466553;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.59675347805023193;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.59924644231796265;
	setAttr ".cel[77].ec" -type "float3" 0.5549438 0.5549438 0.5549438 ;
	setAttr ".cel[78].ep" 0.6001853346824646;
	setAttr ".cel[78].ec" -type "float3" 0.73992503 0.73992503 0.73992503 ;
	setAttr ".cel[79].ep" 0.60128617286682129;
	setAttr ".cel[79].ec" -type "float3" 0.47355202 0.47355202 0.47355202 ;
	setAttr ".cel[80].ep" 0.603973388671875;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.63403421640396118;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.63568282127380371;
	setAttr ".cel[82].ec" -type "float3" 0.67511952 0.67511952 0.67511952 ;
	setAttr ".cel[83].ep" 0.63630372285842896;
	setAttr ".cel[83].ec" -type "float3" 0.9001593 0.9001593 0.9001593 ;
	setAttr ".cel[84].ep" 0.6370316743850708;
	setAttr ".cel[84].ec" -type "float3" 0.57610196 0.57610196 0.57610196 ;
	setAttr ".cel[85].ep" 0.63880878686904907;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.67298275232315063;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.67552077770233154;
	setAttr ".cel[87].ec" -type "float3" 0.67459518 0.67459518 0.67459518 ;
	setAttr ".cel[88].ep" 0.67647665739059448;
	setAttr ".cel[88].ec" -type "float3" 0.8994602 0.8994602 0.8994602 ;
	setAttr ".cel[89].ep" 0.67759734392166138;
	setAttr ".cel[89].ec" -type "float3" 0.57565457 0.57565457 0.57565457 ;
	setAttr ".cel[90].ep" 0.68033307790756226;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.70202797651290894;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.70437520742416382;
	setAttr ".cel[92].ec" -type "float3" 0.64023924 0.64023924 0.64023924 ;
	setAttr ".cel[93].ep" 0.70525920391082764;
	setAttr ".cel[93].ec" -type "float3" 0.85365236 0.85365236 0.85365236 ;
	setAttr ".cel[94].ep" 0.70629560947418213;
	setAttr ".cel[94].ec" -type "float3" 0.54633749 0.54633749 0.54633749 ;
	setAttr ".cel[95].ep" 0.70882570743560791;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.74565881490707397;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.74749404191970825;
	setAttr ".cel[97].ec" -type "float3" 0.52032596 0.52032596 0.52032596 ;
	setAttr ".cel[98].ep" 0.74818527698516846;
	setAttr ".cel[98].ec" -type "float3" 0.69376796 0.69376796 0.69376796 ;
	setAttr ".cel[99].ep" 0.74899566173553467;
	setAttr ".cel[99].ec" -type "float3" 0.44401151 0.44401151 0.44401151 ;
	setAttr ".cel[100].ep" 0.75097393989562988;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.78772330284118652;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.78979521989822388;
	setAttr ".cel[102].ec" -type "float3" 0.68979037 0.68979037 0.68979037 ;
	setAttr ".cel[103].ep" 0.79057556390762329;
	setAttr ".cel[103].ec" -type "float3" 0.91972047 0.91972047 0.91972047 ;
	setAttr ".cel[104].ep" 0.79149043560028076;
	setAttr ".cel[104].ec" -type "float3" 0.58862108 0.58862108 0.58862108 ;
	setAttr ".cel[105].ep" 0.79372382164001465;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.82269257307052612;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.82513701915740967;
	setAttr ".cel[107].ec" -type "float3" 0.51579577 0.51579577 0.51579577 ;
	setAttr ".cel[108].ep" 0.82605761289596558;
	setAttr ".cel[108].ec" -type "float3" 0.68772769 0.68772769 0.68772769 ;
	setAttr ".cel[109].ep" 0.82713699340820312;
	setAttr ".cel[109].ec" -type "float3" 0.44014573 0.44014573 0.44014573 ;
	setAttr ".cel[110].ep" 0.82977187633514404;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.8636201024055481;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.86546719074249268;
	setAttr ".cel[112].ec" -type "float3" 0.56473505 0.56473505 0.56473505 ;
	setAttr ".cel[113].ep" 0.86616283655166626;
	setAttr ".cel[113].ec" -type "float3" 0.75298005 0.75298005 0.75298005 ;
	setAttr ".cel[114].ep" 0.86697840690612793;
	setAttr ".cel[114].ec" -type "float3" 0.48190722 0.48190722 0.48190722 ;
	setAttr ".cel[115].ep" 0.86896944046020508;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.89827901124954224;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.89988422393798828;
	setAttr ".cel[117].ec" -type "float3" 0.63614851 0.63614851 0.63614851 ;
	setAttr ".cel[118].ep" 0.90048885345458984;
	setAttr ".cel[118].ec" -type "float3" 0.848198 0.848198 0.848198 ;
	setAttr ".cel[119].ep" 0.90119761228561401;
	setAttr ".cel[119].ec" -type "float3" 0.54284674 0.54284674 0.54284674 ;
	setAttr ".cel[120].ep" 0.90292799472808838;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.93727636337280273;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.93990057706832886;
	setAttr ".cel[122].ec" -type "float3" 0.67779797 0.67779797 0.67779797 ;
	setAttr ".cel[123].ep" 0.94088888168334961;
	setAttr ".cel[123].ec" -type "float3" 0.90373069 0.90373069 0.90373069 ;
	setAttr ".cel[124].ep" 0.94204765558242798;
	setAttr ".cel[124].ec" -type "float3" 0.57838762 0.57838762 0.57838762 ;
	setAttr ".cel[125].ep" 0.94487637281417847;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.97931164503097534;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.98099613189697266;
	setAttr ".cel[127].ec" -type "float3" 0.6143049 0.6143049 0.6143049 ;
	setAttr ".cel[128].ep" 0.98163050413131714;
	setAttr ".cel[128].ec" -type "float3" 0.81907326 0.81907326 0.81907326 ;
	setAttr ".cel[129].ep" 0.98237431049346924;
	setAttr ".cel[129].ec" -type "float3" 0.52420688 0.52420688 0.52420688 ;
	setAttr ".cel[130].ep" 0.98419004678726196;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 1;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialSleeperThreadsThreadlets";
	rename -uid "110B3054-1C47-42FA-E9BE-9E9D667C41E3";
createNode plusMinusAverage -n "MaterialSleeperThreadsFibrous";
	rename -uid "C0B67608-9343-F0EA-4F79-A0801C403941";
	setAttr -s 6 ".i1[5]"  0.016000001;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialSleeperThreadsFibrous0";
	rename -uid "9E10B8F3-3C44-7E8C-3680-29B99F85D446";
	setAttr ".i2" 0.99;
createNode multDL -n "MaterialSleeperThreadsFibrous1";
	rename -uid "9EA126C6-6B48-1677-A248-DAA7E9852307";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialSleeperThreadsFibrous2";
	rename -uid "D5165BF8-2744-ACEF-9761-F89F23F52E2E";
	setAttr ".i2" 0.09;
createNode multDL -n "MaterialSleeperThreadsFibrous3";
	rename -uid "DDE5744D-D644-AF85-F035-2DB649397031";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSleeperThreadsFibrous4";
	rename -uid "2CC1C025-1441-3B74-57E8-B9B9179E666A";
	setAttr ".i2" 0.09;
createNode multDL -n "MaterialSleeperThreadsLimited";
	rename -uid "59695E03-AA43-AD52-18AA-CD906FA53AD3";
createNode clamp -n "MaterialSleeperThreadsOccupiedLimit";
	rename -uid "57C0BE1A-024A-FFFD-330C-97A503FEF32C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSleeperThreadsOccupied";
	rename -uid "AB670B92-5F4F-86D1-010D-03984FFBB5D5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.17299999296665192;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.26899999380111694;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialSleeperThreadsPaleThreads";
	rename -uid "EB61E12A-9140-1326-F2B0-35AC8A54CCA4";
	setAttr -s 5 ".i1[4]"  0.16;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSleeperThreadsPaleThreads0";
	rename -uid "0B420690-D54F-75D7-9A6F-3DBC9381E654";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSleeperThreadsPaleThreads1";
	rename -uid "FA62F1FD-AD48-D978-C61A-F68F97A545EA";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialSleeperThreadsPaleThreads2";
	rename -uid "A2D35234-9A41-4017-7C54-DEB22AB90FBB";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialSleeperThreadsPaleThreads3";
	rename -uid "2F0E4A87-9B4E-C46F-69C8-4BA5735EE7A0";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "MaterialSleeperThreadsLifting";
	rename -uid "1AAB807D-0641-089B-355C-97B9DF555827";
	setAttr -s 5 ".i1[4]"  0.059999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSleeperThreadsLifting0";
	rename -uid "C63DACF0-6F47-B8AA-188F-54A5706CD3FE";
	setAttr ".i2" 0.15;
createNode multDL -n "MaterialSleeperThreadsLifting1";
	rename -uid "2BCF53EA-354D-D129-E516-C39892A5C284";
	setAttr ".i2" 0.645;
createNode multDL -n "MaterialSleeperThreadsLifting2";
	rename -uid "9CC14438-7044-700B-7CE8-F39324422608";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialSleeperThreadsLifting3";
	rename -uid "DAFFBEB8-684D-4E26-4ED6-B2A2659041E9";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialSleeperThreadsFibreWidth";
	rename -uid "DAC047B2-D048-A50E-876E-5CAA16D9E5A9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSleeperThreadsFibreWidth0";
	rename -uid "CCA0C020-9248-4777-CF41-EC97C82E5BE1";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialSleeperThreadsFibreWidth1";
	rename -uid "90FED4D7-0841-91AC-6EA1-51AF5599F25E";
	setAttr ".i2" 0.42;
createNode clamp -n "MaterialSleeperThreadsColourInputLimit";
	rename -uid "64D34CF0-FB42-7E52-DDE1-5B92FA3F84C1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSleeperThreadsReliefInputLimit";
	rename -uid "2DAA0B3A-0645-F2C1-C364-C387CD14C617";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSleeperThreadsFinishInputLimit";
	rename -uid "3F42F58D-9C46-8D09-9976-CFAB401908BC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSleeperThreadsBody";
	rename -uid "EC802B59-C84E-7EC8-E922-72A2521FCF0D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.052860647 0.033104766 0.02121901 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.24228112 0.18447499 0.13286832 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.45641103 0.41254261 0.31398872 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.74540418 0.68668532 0.56471151 ;
createNode ramp -n "MaterialSleeperThreadsFinish";
	rename -uid "D5227CF3-7248-A536-6D2C-109B6D036C63";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.949 0.949 0.949 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.74949998 0.74949998 0.74949998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialSleeperThreadsFieldSection";
	rename -uid "0E3EC01C-7F40-8C5E-D7B2-DB96A39E14D9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSleeperThreads";
	rename -uid "F9E8C905-9842-A788-FF77-F3B130FACA8B";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 17.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.211 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 39.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 8.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.216 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437999963760376;
	setAttr ".specular_anisotropy" 0.27300000190734863;
	setAttr ".subsurface" 0.12600000202655792;
	setAttr ".subsurface_scale" 0.0316;
	setAttr ".coat" 0.010999999940395355;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [17.3, 22.6, 0.211], \"componentUuid\": \"4c4154e7-42bf-5aa2-9ef2-0411ee78a5bf\", \"composition\": \"Grey mycelial cords and finer lateral strands\", \"coverageMode\": \"cutout\", \"depthCm\": 0.211, \"digest\": \"665d7acb295cd5713b3890c9c57a93c2c221d668f529fed0b964c79e2d074e6f\", \"domain\": \"surfaceHeight\", \"evidence\": \"Pale cords follow timber crevices and can cross adjoining masonry. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Timber fungus\", \"fineMm\": 0.216, \"finish\": \"Slate cores and fine pale edges\", \"heightCm\": 22.6, \"high\": 0.949, \"ior\": 1.438, \"key\": \"SleeperThreads\", \"largeMm\": 39.3, \"layerUuid\": \"e173965d-7779-5ff7-8c64-29558dad7f29\", \"liquid\": false, \"low\": 0.55, \"midMm\": 8.4, \"name\": \"Cellar sleeper, pale strands\", \"objectUuid\": \"2a8b7439-8100-5a2b-b1ee-7489583d50f1\", \"offset\": 0.57, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Damp back of a concealed cellar sleeper\", \"placementRules\": {\"opposite\": null, \"phase\": \"exposed\", \"pores\": \"unresolved\", \"position\": [0.57, 0.287, 0.417, 0.41], \"profile\": {\"angle\": 3, \"count\": 13, \"warp\": 0.121}, \"seat\": \"9ee45d97-5bb8-5384-9d31-7d1b3e97b623\", \"side\": 1, \"support\": {\"asset\": \"DealBoards\", \"book\": \"Joiner\", \"digest\": \"94c4af050a9a604879ccdb3609378eb32a7ff7f4d5fb8e0982f9e49b931de3fd\", \"kind\": \"support\", \"uuid\": \"ed962d90-4c5b-54d6-adde-5f2fcc6596d7\"}}, \"process\": \"study_fungus_cords\", \"runs\": 13, \"settings\": {\"anisotropy\": 0.273, \"coat\": 0.011, \"subsurface\": 0.126, \"subsurfaceMm\": 0.316}, \"sources\": [\"https://www.engineshed.scot/building-advice/building-materials/timber/\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Forked threads under thin overgrowth\", \"tones\": [\"413328\", \"877766\", \"b4ac98\", \"e0d8c6\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"3cf65730-950b-52cc-9ea8-f8de801740ad\", \"warpFraction\": 0.121, \"widthCm\": 17.3}");
createNode bump2d -n "MaterialSleeperThreadsImpression";
	rename -uid "E9D55ABD-2D47-50A6-1E6A-1080602895E8";
	setAttr ".bd" 0.210999995470047;
createNode shadingEngine -n "MaterialSleeperThreadsCasting";
	rename -uid "D6728139-9D49-F0EC-232E-16A375BB7E6B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "0204CF60-2E4B-1CC2-E08F-A29CF52E9850";
createNode polyCube -n "polyCube1";
	rename -uid "F53CF45E-5E4D-C385-3ECC-6CA6CC3B2B01";
	setAttr ".w" 17.3;
	setAttr ".h" 3.806;
	setAttr ".d" 22.6;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel1";
	rename -uid "2FD00DF3-3145-D5A0-257C-279F6398CA52";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSleeperThreadsRead";
	rename -uid "FAEC4947-AE4B-25C3-1120-79B6BF0A56FA";
createNode ramp -n "MaterialJointCordsBreadth";
	rename -uid "790EADAC-DE45-C5ED-BA8E-BEA5B13438B1";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialJointCordsBreadthFrame";
	rename -uid "47FF55A1-1044-4DDC-A2F6-209BE6CA8A3B";
createNode ramp -n "MaterialJointCordsLength";
	rename -uid "52A4A8EE-E14B-706D-A553-B7824A6E974B";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialJointCordsLengthFrame";
	rename -uid "3D467717-F249-DB83-1293-6D8229CEE885";
createNode noise -n "MaterialJointCordsColourCloud";
	rename -uid "C78E63B7-134C-DB0B-C3F4-30A02191225B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialJointCordsColourCloudMatrix";
	rename -uid "A6AC22E6-644D-AB18-DEC1-F38ED5AD19DD";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.90710449 0.77139282 ;
createNode noise -n "MaterialJointCordsVelour";
	rename -uid "5E5F9420-684C-98EB-5032-EDB31185DC1B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialJointCordsVelourMatrix";
	rename -uid "9AE62CD9-E646-8B9B-9771-EA8516FC4D76";
	setAttr ".re" -type "float2" 19 45 ;
	setAttr ".of" -type "float2" 0.840271 0.45658875 ;
createNode noise -n "MaterialJointCordsFinalTooth";
	rename -uid "161A3B97-C14A-D66A-CDBF-F9A7E88D67D7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialJointCordsFinalToothMatrix";
	rename -uid "8016FC08-B64F-A31E-5B65-1E82A52B49FD";
	setAttr ".re" -type "float2" 164 483 ;
	setAttr ".of" -type "float2" 0.72068787 0.001373291 ;
createNode plusMinusAverage -n "MaterialJointCordsFold";
	rename -uid "FDCEE03F-8F48-21E9-8A93-6FB2DCFBF45A";
	setAttr -s 4 ".i1[3]"  -0.063840002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialJointCordsFold0";
	rename -uid "EA813B22-9447-F9A9-88D7-D28B80E1C231";
	setAttr ".i2" 1;
createNode multDL -n "MaterialJointCordsFold1";
	rename -uid "994565AA-0442-71DC-B9D2-E48A9F25E955";
	setAttr ".i2" 0.10507000000000001;
createNode multDL -n "MaterialJointCordsFold2";
	rename -uid "C9620948-D845-57F9-F3E0-D885CF6EE028";
	setAttr ".i2" 0.02261;
createNode plusMinusAverage -n "MaterialJointCordsIrregularPatchX";
	rename -uid "966A44C0-174F-674E-3A3D-CAB68FD9F0E0";
	setAttr -s 3 ".i1[2]"  -2.50817847;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialJointCordsIrregularPatchX0";
	rename -uid "971057BF-2442-717E-A6D6-0A8A655F4CBD";
	setAttr ".i2" 4.5281577185988438;
createNode multDL -n "MaterialJointCordsIrregularPatchX1";
	rename -uid "37484365-0D44-C761-F254-498A28DF113E";
	setAttr ".i2" 0.39616246703480984;
createNode plusMinusAverage -n "MaterialJointCordsIrregularPatchY";
	rename -uid "9135D897-0845-E616-A546-C79BC0E73BFA";
	setAttr -s 3 ".i1[2]"  -0.70910412;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialJointCordsIrregularPatchY0";
	rename -uid "2C11550C-A04B-EFE1-AA89-9FA173C13010";
	setAttr ".i2" -0.14287826679943963;
createNode multDL -n "MaterialJointCordsIrregularPatchY1";
	rename -uid "DAB4586A-3F44-CCB1-DC1F-5C8D5383C32E";
	setAttr ".i2" 1.6331060624454845;
createNode multDL -n "MaterialJointCordsIrregularPatchUU";
	rename -uid "17E476BF-4D43-8C9A-4645-E59BCC9AC2DD";
createNode multDL -n "MaterialJointCordsIrregularPatchVV";
	rename -uid "490AC708-0A49-39C8-5FE2-9B94372CD893";
createNode plusMinusAverage -n "MaterialJointCordsIrregularPatchRadius";
	rename -uid "2B1A86C5-4E4F-24F8-84D5-0C8058E586FF";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialJointCordsIrregularPatchRadius0";
	rename -uid "4B1BA708-A24A-111F-AB9A-2EBF4C5FC550";
	setAttr ".i2" 1;
createNode multDL -n "MaterialJointCordsIrregularPatchRadius1";
	rename -uid "2E3E0195-7C4D-9E34-0588-B69E5E17FF53";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialJointCordsFeather";
	rename -uid "591F1977-3342-BA27-21AC-A5B3E439038D";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialJointCordsFeather0";
	rename -uid "48657105-B642-EB9F-9957-4EB520B054D6";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialJointCordsFeather1";
	rename -uid "A6ED181B-664B-C2BD-BD10-498F5A91072F";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialJointCordsFeather2";
	rename -uid "61CD01D6-2A4B-E7A8-8582-ADB65DF7C685";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialJointCordsFeather3";
	rename -uid "58E44082-7A48-DA77-5345-28AD005A8A4D";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialJointCordsFuzz";
	rename -uid "D522D24B-794C-15F6-B085-09BF0FC097A3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialJointCordsFuzzMatrix";
	rename -uid "D1A24138-3C43-DF26-390A-85AE119BC343";
	setAttr ".re" -type "float2" 234 215 ;
	setAttr ".of" -type "float2" 0.0018615723 0.21089172 ;
	setAttr ".r" 5;
createNode plusMinusAverage -n "MaterialJointCordsStem";
	rename -uid "E1464517-EF4B-BDD5-D390-B2BE5B1FEAAA";
	setAttr -s 2 ".i1[1]"  -0.51200002;
createNode multDL -n "MaterialJointCordsStem0";
	rename -uid "6E6E8919-F245-D539-6A2D-E4A6AC5D98A0";
	setAttr ".i2" 1;
createNode multDL -n "MaterialJointCordsLongFork";
	rename -uid "32BD57D2-F84C-3358-7345-FD8E589C05AB";
createNode noise -n "MaterialJointCordsWander";
	rename -uid "457C53ED-F847-DB3F-1760-D9BA7500252D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialJointCordsWanderMatrix";
	rename -uid "2AC44B77-9343-CD3C-74B8-3587992D9A46";
	setAttr ".re" -type "float2" 19 26 ;
	setAttr ".of" -type "float2" 0.59085083 0.65089417 ;
createNode plusMinusAverage -n "MaterialJointCordsCordAxis";
	rename -uid "2B7B7076-DB4F-FE0D-4E15-07A5912DA8D7";
	setAttr -s 4 ".i1[3]"  0.48800001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialJointCordsCordAxis0";
	rename -uid "4B3B1C30-F147-845D-6174-C3A65307B892";
	setAttr ".i2" 1.61;
createNode multDL -n "MaterialJointCordsCordAxis1";
	rename -uid "F9D85676-4248-B69B-30FD-93954006D918";
	setAttr ".i2" -1.08;
createNode multDL -n "MaterialJointCordsCordAxis2";
	rename -uid "96FDB346-4843-D38D-FF1D-2189DBB5CEB7";
	setAttr ".i2" 0.019;
createNode clamp -n "MaterialJointCordsThickCordsLimit";
	rename -uid "B393FF9C-1040-397A-ECD4-858ED2708144";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialJointCordsThickCords";
	rename -uid "AD77DC6D-A846-42B9-F004-0ABF62042244";
	setAttr ".in" 2;
	setAttr -s 37 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.043023329228162766;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.051288023591041565;
	setAttr ".cel[2].ec" -type "float3" 0.69126022 0.69126022 0.69126022 ;
	setAttr ".cel[3].ep" 0.054400701075792313;
	setAttr ".cel[3].ec" -type "float3" 0.92168027 0.92168027 0.92168027 ;
	setAttr ".cel[4].ep" 0.058050047606229782;
	setAttr ".cel[4].ec" -type "float3" 0.5898754 0.5898754 0.5898754 ;
	setAttr ".cel[5].ep" 0.066958747804164886;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.17758235335350037;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.19034089148044586;
	setAttr ".cel[7].ec" -type "float3" 0.53244317 0.53244317 0.53244317 ;
	setAttr ".cel[8].ep" 0.19514605402946472;
	setAttr ".cel[8].ec" -type "float3" 0.70992422 0.70992422 0.70992422 ;
	setAttr ".cel[9].ep" 0.20077970623970032;
	setAttr ".cel[9].ec" -type "float3" 0.45435151 0.45435151 0.45435151 ;
	setAttr ".cel[10].ep" 0.21453242003917694;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.354471355676651;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.36793914437294006;
	setAttr ".cel[12].ec" -type "float3" 0.72622842 0.72622842 0.72622842 ;
	setAttr ".cel[13].ep" 0.37301144003868103;
	setAttr ".cel[13].ec" -type "float3" 0.96830457 0.96830457 0.96830457 ;
	setAttr ".cel[14].ep" 0.37895825505256653;
	setAttr ".cel[14].ec" -type "float3" 0.61971492 0.61971492 0.61971492 ;
	setAttr ".cel[15].ep" 0.39347547292709351;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.47923329472541809;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.48915970325469971;
	setAttr ".cel[17].ec" -type "float3" 0.65245998 0.65245998 0.65245998 ;
	setAttr ".cel[18].ep" 0.49289819598197937;
	setAttr ".cel[18].ec" -type "float3" 0.86994666 0.86994666 0.86994666 ;
	setAttr ".cel[19].ep" 0.4972812831401825;
	setAttr ".cel[19].ec" -type "float3" 0.55676585 0.55676585 0.55676585 ;
	setAttr ".cel[20].ep" 0.50798118114471436;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.61654657125473022;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.62661248445510864;
	setAttr ".cel[22].ec" -type "float3" 0.7239722 0.7239722 0.7239722 ;
	setAttr ".cel[23].ep" 0.63040351867675781;
	setAttr ".cel[23].ec" -type "float3" 0.96529627 0.96529627 0.96529627 ;
	setAttr ".cel[24].ep" 0.63484823703765869;
	setAttr ".cel[24].ec" -type "float3" 0.61778963 0.61778963 0.61778963 ;
	setAttr ".cel[25].ep" 0.6456984281539917;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.75146138668060303;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.76129263639450073;
	setAttr ".cel[27].ec" -type "float3" 0.65477622 0.65477622 0.65477622 ;
	setAttr ".cel[28].ep" 0.76499533653259277;
	setAttr ".cel[28].ec" -type "float3" 0.87303495 0.87303495 0.87303495 ;
	setAttr ".cel[29].ep" 0.76933640241622925;
	setAttr ".cel[29].ec" -type "float3" 0.5587424 0.5587424 0.5587424 ;
	setAttr ".cel[30].ep" 0.77993369102478027;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.92166668176651001;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.93144083023071289;
	setAttr ".cel[32].ec" -type "float3" 0.71117687 0.71117687 0.71117687 ;
	setAttr ".cel[33].ep" 0.93512195348739624;
	setAttr ".cel[33].ec" -type "float3" 0.94823581 0.94823581 0.94823581 ;
	setAttr ".cel[34].ep" 0.93943780660629272;
	setAttr ".cel[34].ec" -type "float3" 0.60687089 0.60687089 0.60687089 ;
	setAttr ".cel[35].ep" 0.94997358322143555;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 1;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialJointCordsSideForks";
	rename -uid "E294BDC6-D64A-08F5-F6C4-4BA4AB81648A";
	setAttr -s 4 ".i1[3]"  -0.061999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialJointCordsSideForks0";
	rename -uid "3BE4A87F-314F-97E3-C734-2BAB723F4744";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialJointCordsSideForks1";
	rename -uid "5D9796DD-6D4F-CD59-83D3-31947DDFEE90";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialJointCordsSideForks2";
	rename -uid "F322D09A-7545-48EC-23B2-6CAA06C14BA3";
	setAttr ".i2" 0.021;
createNode clamp -n "MaterialJointCordsFineCordsLimit";
	rename -uid "A6190E3D-A54E-8B27-146E-F880906C29AB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialJointCordsFineCords";
	rename -uid "1A98B73B-5F41-CA4A-785D-CEADE16AC2C5";
	setAttr ".in" 2;
	setAttr -s 72 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.02006150409579277;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.024599568918347359;
	setAttr ".cel[2].ec" -type "float3" 0.52982032 0.52982032 0.52982032 ;
	setAttr ".cel[3].ep" 0.026308711618185043;
	setAttr ".cel[3].ec" -type "float3" 0.7064271 0.7064271 0.7064271 ;
	setAttr ".cel[4].ep" 0.028312532231211662;
	setAttr ".cel[4].ec" -type "float3" 0.45211336 0.45211336 0.45211336 ;
	setAttr ".cel[5].ep" 0.033204212784767151;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.092707470059394836;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.096701562404632568;
	setAttr ".cel[7].ec" -type "float3" 0.67118907 0.67118907 0.67118907 ;
	setAttr ".cel[8].ep" 0.098205827176570892;
	setAttr ".cel[8].ec" -type "float3" 0.8949188 0.8949188 0.8949188 ;
	setAttr ".cel[9].ep" 0.099969454109668732;
	setAttr ".cel[9].ec" -type "float3" 0.57274801 0.57274801 0.57274801 ;
	setAttr ".cel[10].ep" 0.10427477210760117;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.16470795869827271;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.16819918155670166;
	setAttr ".cel[12].ec" -type "float3" 0.63309711 0.63309711 0.63309711 ;
	setAttr ".cel[13].ep" 0.16951406002044678;
	setAttr ".cel[13].ec" -type "float3" 0.84412944 0.84412944 0.84412944 ;
	setAttr ".cel[14].ep" 0.1710556298494339;
	setAttr ".cel[14].ec" -type "float3" 0.54024285 0.54024285 0.54024285 ;
	setAttr ".cel[15].ep" 0.17481890320777893;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.24256320297718048;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.24703830480575562;
	setAttr ".cel[17].ec" -type "float3" 0.71060938 0.71060938 0.71060938 ;
	setAttr ".cel[18].ep" 0.24872373044490814;
	setAttr ".cel[18].ec" -type "float3" 0.94747913 0.94747913 0.94747913 ;
	setAttr ".cel[19].ep" 0.2506997287273407;
	setAttr ".cel[19].ec" -type "float3" 0.60638666 0.60638666 0.60638666 ;
	setAttr ".cel[20].ep" 0.25552353262901306;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.30286779999732971;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.30754905939102173;
	setAttr ".cel[22].ec" -type "float3" 0.51014447 0.51014447 0.51014447 ;
	setAttr ".cel[23].ep" 0.3093121349811554;
	setAttr ".cel[23].ec" -type "float3" 0.68019259 0.68019259 0.68019259 ;
	setAttr ".cel[24].ep" 0.31137919425964355;
	setAttr ".cel[24].ec" -type "float3" 0.43532327 0.43532327 0.43532327 ;
	setAttr ".cel[25].ep" 0.31642523407936096;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.38955587148666382;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.39332735538482666;
	setAttr ".cel[27].ec" -type "float3" 0.66299886 0.66299886 0.66299886 ;
	setAttr ".cel[28].ep" 0.39474779367446899;
	setAttr ".cel[28].ec" -type "float3" 0.88399845 0.88399845 0.88399845 ;
	setAttr ".cel[29].ep" 0.39641311764717102;
	setAttr ".cel[29].ec" -type "float3" 0.565759 0.565759 0.565759 ;
	setAttr ".cel[30].ep" 0.40047848224639893;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.44705396890640259;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.45129665732383728;
	setAttr ".cel[32].ec" -type "float3" 0.55659622 0.55659622 0.55659622 ;
	setAttr ".cel[33].ep" 0.45289453864097595;
	setAttr ".cel[33].ec" -type "float3" 0.74212831 0.74212831 0.74212831 ;
	setAttr ".cel[34].ep" 0.45476794242858887;
	setAttr ".cel[34].ec" -type "float3" 0.47496212 0.47496212 0.47496212 ;
	setAttr ".cel[35].ep" 0.45934122800827026;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.53662669658660889;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.54081213474273682;
	setAttr ".cel[37].ec" -type "float3" 0.59861076 0.59861076 0.59861076 ;
	setAttr ".cel[38].ep" 0.5423884391784668;
	setAttr ".cel[38].ec" -type "float3" 0.79814768 0.79814768 0.79814768 ;
	setAttr ".cel[39].ep" 0.54423660039901733;
	setAttr ".cel[39].ec" -type "float3" 0.51081449 0.51081449 0.51081449 ;
	setAttr ".cel[40].ep" 0.54874813556671143;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.61488014459609985;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.61820948123931885;
	setAttr ".cel[42].ec" -type "float3" 0.61597228 0.61597228 0.61597228 ;
	setAttr ".cel[43].ep" 0.61946338415145874;
	setAttr ".cel[43].ec" -type "float3" 0.82129639 0.82129639 0.82129639 ;
	setAttr ".cel[44].ep" 0.62093347311019897;
	setAttr ".cel[44].ec" -type "float3" 0.5256297 0.5256297 0.5256297 ;
	setAttr ".cel[45].ep" 0.62452220916748047;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.67753714323043823;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.68068188428878784;
	setAttr ".cel[47].ec" -type "float3" 0.64006871 0.64006871 0.64006871 ;
	setAttr ".cel[48].ep" 0.68186622858047485;
	setAttr ".cel[48].ec" -type "float3" 0.85342491 0.85342491 0.85342491 ;
	setAttr ".cel[49].ep" 0.68325483798980713;
	setAttr ".cel[49].ec" -type "float3" 0.54619193 0.54619193 0.54619193 ;
	setAttr ".cel[50].ep" 0.68664455413818359;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.75343126058578491;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.75728482007980347;
	setAttr ".cel[52].ec" -type "float3" 0.5812313 0.5812313 0.5812313 ;
	setAttr ".cel[53].ep" 0.75873619318008423;
	setAttr ".cel[53].ec" -type "float3" 0.774975 0.774975 0.774975 ;
	setAttr ".cel[54].ep" 0.7604377269744873;
	setAttr ".cel[54].ec" -type "float3" 0.49598402 0.49598402 0.49598402 ;
	setAttr ".cel[55].ep" 0.76459157466888428;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.8137856125831604;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.81741297245025635;
	setAttr ".cel[57].ec" -type "float3" 0.67924607 0.67924607 0.67924607 ;
	setAttr ".cel[58].ep" 0.81877917051315308;
	setAttr ".cel[58].ec" -type "float3" 0.90566146 0.90566146 0.90566146 ;
	setAttr ".cel[59].ep" 0.82038086652755737;
	setAttr ".cel[59].ec" -type "float3" 0.57962334 0.57962334 0.57962334 ;
	setAttr ".cel[60].ep" 0.82429087162017822;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.88420534133911133;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.88746142387390137;
	setAttr ".cel[62].ec" -type "float3" 0.51444405 0.51444405 0.51444405 ;
	setAttr ".cel[63].ep" 0.88868778944015503;
	setAttr ".cel[63].ec" -type "float3" 0.68592542 0.68592542 0.68592542 ;
	setAttr ".cel[64].ep" 0.890125572681427;
	setAttr ".cel[64].ec" -type "float3" 0.43899229 0.43899229 0.43899229 ;
	setAttr ".cel[65].ep" 0.89363539218902588;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.94722378253936768;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.95144134759902954;
	setAttr ".cel[67].ec" -type "float3" 0.56799573 0.56799573 0.56799573 ;
	setAttr ".cel[68].ep" 0.9530298113822937;
	setAttr ".cel[68].ec" -type "float3" 0.75732768 0.75732768 0.75732768 ;
	setAttr ".cel[69].ep" 0.95489215850830078;
	setAttr ".cel[69].ec" -type "float3" 0.48468971 0.48468971 0.48468971 ;
	setAttr ".cel[70].ep" 0.95943838357925415;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 1;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialJointCordsThreadlets";
	rename -uid "68DB6E04-F04C-D7B5-53D6-C4BD4B73DDB1";
createNode plusMinusAverage -n "MaterialJointCordsFibrous";
	rename -uid "60CCD53D-0C4B-A126-9BD9-F494BF1B4288";
	setAttr -s 6 ".i1[5]"  0.016000001;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialJointCordsFibrous0";
	rename -uid "09C56485-A340-69F2-6EDD-01AFC9B4590C";
	setAttr ".i2" 0.99;
createNode multDL -n "MaterialJointCordsFibrous1";
	rename -uid "03857460-A44F-268D-8195-09980685B1FA";
	setAttr ".i2" 0.95;
createNode multDL -n "MaterialJointCordsFibrous2";
	rename -uid "2FB96B15-E141-B83D-FCF8-27BEA591EB79";
	setAttr ".i2" 0.09;
createNode multDL -n "MaterialJointCordsFibrous3";
	rename -uid "DD67BFAD-EC4F-1024-5518-8BAC99F8CDB7";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialJointCordsFibrous4";
	rename -uid "7AA22150-7548-FF79-1899-0DA704A4F50C";
	setAttr ".i2" 0.09;
createNode multDL -n "MaterialJointCordsLimited";
	rename -uid "9B67ACBE-7F4D-1F07-6732-3B8ED752ABA7";
createNode clamp -n "MaterialJointCordsOccupiedLimit";
	rename -uid "59FC08AD-9146-894D-039F-63BCFBCF5D79";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialJointCordsOccupied";
	rename -uid "282DCA1E-764A-79D9-8063-6F85A087D080";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.17299999296665192;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.26899999380111694;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialJointCordsPaleThreads";
	rename -uid "66AB31A1-8745-7AB7-93DA-18831D3EF0D7";
	setAttr -s 5 ".i1[4]"  0.16;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialJointCordsPaleThreads0";
	rename -uid "2AF872B6-864B-D391-97E0-E0837CB424D2";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialJointCordsPaleThreads1";
	rename -uid "74DDB396-2748-154F-4EA8-348725306962";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialJointCordsPaleThreads2";
	rename -uid "AD03D200-E74E-B845-F361-C1A427B195CB";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialJointCordsPaleThreads3";
	rename -uid "EF131BBA-1D4B-72FB-74F6-15980DE02D6B";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "MaterialJointCordsLifting";
	rename -uid "D8F21E8F-5A41-41EB-C4D4-F99D2447A763";
	setAttr -s 5 ".i1[4]"  0.059999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialJointCordsLifting0";
	rename -uid "2244DFE4-F349-F525-2FBB-16B81F3443A6";
	setAttr ".i2" 0.15;
createNode multDL -n "MaterialJointCordsLifting1";
	rename -uid "F1134BC3-0E4D-6E0D-5434-C4859EFB00AC";
	setAttr ".i2" 0.645;
createNode multDL -n "MaterialJointCordsLifting2";
	rename -uid "F36E5998-5D47-2F25-BF81-CF9651545595";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialJointCordsLifting3";
	rename -uid "6ED0EDD3-5949-2056-46B8-B18264DA3809";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialJointCordsFibreWidth";
	rename -uid "278F5134-9841-480B-76A0-228A76391BBE";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialJointCordsFibreWidth0";
	rename -uid "1735FA02-314A-E544-2CEF-769AE8668C76";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialJointCordsFibreWidth1";
	rename -uid "B1709C90-9345-DB22-8713-F6A9730EFB6C";
	setAttr ".i2" 0.42;
createNode clamp -n "MaterialJointCordsColourInputLimit";
	rename -uid "60177946-2245-D7AB-CF72-3EBF63E9C05D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialJointCordsReliefInputLimit";
	rename -uid "EAF777E7-EC46-2112-4425-EC8C61092295";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialJointCordsFinishInputLimit";
	rename -uid "DA197BC1-8745-FD7E-2347-E4B9AB988E81";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialJointCordsBody";
	rename -uid "68BF3E7D-2143-1E50-97E6-1EB520470B6E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.034339808 0.025186859 0.013702083 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.13563333 0.093058966 0.052860647 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.34191442 0.29177064 0.17144111 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.60382736 0.46778381 ;
createNode ramp -n "MaterialJointCordsFinish";
	rename -uid "29A2820D-D447-5F77-B84C-118DAFCD8504";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.949 0.949 0.949 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.74949998 0.74949998 0.74949998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialJointCordsFieldSection";
	rename -uid "36903949-1D4E-42C7-0604-A399D7DF9B5D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialJointCords";
	rename -uid "F64AB8DF-F747-9E5B-37B7-449EF5B695D5";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 6.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.267 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 35 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.41 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.195 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437999963760376;
	setAttr ".specular_anisotropy" 0.27300000190734863;
	setAttr ".subsurface" 0.12600000202655792;
	setAttr ".subsurface_scale" 0.0316;
	setAttr ".coat" 0.010999999940395355;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [6.4, 21.1, 0.267], \"componentUuid\": \"c0737597-f8c3-57a3-b008-91fd6b0044f7\", \"composition\": \"Pale branching cords over a mineral support\", \"coverageMode\": \"cutout\", \"depthCm\": 0.267, \"digest\": \"4b294751011845d48eb874d865fc8c1b314656a1bf13064fdca5d3bb6ddd48d0\", \"domain\": \"surfaceHeight\", \"evidence\": \"Pale cords follow timber crevices and can cross adjoining masonry. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Timber fungus\", \"fineMm\": 0.195, \"finish\": \"Pale dusty ridge with a darker base\", \"heightCm\": 21.1, \"high\": 0.949, \"ior\": 1.438, \"key\": \"JointCords\", \"largeMm\": 35, \"layerUuid\": \"3e66190e-6aab-5b19-8157-c227c3e4fd8e\", \"liquid\": false, \"low\": 0.55, \"midMm\": 3.41, \"name\": \"Masonry joint, fungal cords\", \"objectUuid\": \"35e1d7c7-48d8-5fd5-9c09-d8eefda998be\", \"offset\": 0.512, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Across the mortar return into the timber pocket\", \"placementRules\": {\"opposite\": null, \"phase\": \"attached\", \"pores\": \"unresolved\", \"position\": [0.512, 0.479, 0.22, 0.61], \"profile\": {\"angle\": 5, \"count\": 7, \"warp\": 0.133}, \"seat\": \"ea9b6c2d-bbc9-5250-b3e7-7d3987d91d8b\", \"side\": 1, \"support\": {\"asset\": \"LimePoint\", \"book\": \"Courses\", \"digest\": \"b5ad613303afe66f58968c7f94632ba781b71e21cb80c27ad3ecca40d969699b\", \"kind\": \"support\", \"uuid\": \"0cc50666-4afe-5c0c-bf9a-1cb3401aec9b\"}}, \"process\": \"study_fungus_cords\", \"runs\": 7, \"settings\": {\"anisotropy\": 0.273, \"coat\": 0.011, \"subsurface\": 0.126, \"subsurfaceMm\": 0.316}, \"sources\": [\"https://www.engineshed.scot/building-advice/building-materials/timber/\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Long bundles through the joint\", \"tones\": [\"342c1f\", \"675641\", \"9e9373\", \"d8ccb6\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"6d9fcea6-9502-5691-ab62-3424c6e7619e\", \"warpFraction\": 0.133, \"widthCm\": 6.4}");
createNode bump2d -n "MaterialJointCordsImpression";
	rename -uid "2C1BDBB6-704E-BFBC-4E9B-638F31E5791F";
	setAttr ".bd" 0.2669999897480011;
createNode shadingEngine -n "MaterialJointCordsCasting";
	rename -uid "2F482147-CB45-9288-6074-BB9C7DD60D0D";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "DE8299DF-5F42-80DC-FF7C-E1B1F251C714";
createNode polyCube -n "polyCube2";
	rename -uid "612EF6E1-414F-D43E-097B-B282EBB56E22";
	setAttr ".w" 6.4;
	setAttr ".h" 1.4080000000000001;
	setAttr ".d" 21.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel2";
	rename -uid "CA170AF4-B341-E622-87F5-82BD4D4FC0CE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialJointCordsRead";
	rename -uid "4C3D55C6-6E4A-15AB-C468-65AA0DC87D35";
createNode ramp -n "MaterialArchFanBreadth";
	rename -uid "EA0069F2-EF41-3661-5AFE-018E1E9F753B";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialArchFanBreadthFrame";
	rename -uid "F59869E7-B640-077C-28B4-14AF8DF1864F";
createNode ramp -n "MaterialArchFanLength";
	rename -uid "D9CD130B-F246-1D1E-6A9C-15A50695BB1A";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialArchFanLengthFrame";
	rename -uid "53C8E84F-FC4D-4F8B-7B6A-95AEB64AB873";
createNode noise -n "MaterialArchFanColourCloud";
	rename -uid "00B54127-8645-CAE3-2747-01900F17AFAE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialArchFanColourCloudMatrix";
	rename -uid "C4E84E2A-A740-0E29-8CD0-FE82FFCE322B";
	setAttr ".re" -type "float2" 5 2 ;
	setAttr ".of" -type "float2" 0.99255371 0.065963745 ;
createNode noise -n "MaterialArchFanVelour";
	rename -uid "6E439E88-F24B-8B98-2CE6-0D921F54A12B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 9;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialArchFanVelourMatrix";
	rename -uid "382D41FB-264D-E3E0-08D3-C593A209110B";
	setAttr ".re" -type "float2" 3 1 ;
	setAttr ".of" -type "float2" 0.81947327 0.31466675 ;
createNode noise -n "MaterialArchFanFinalTooth";
	rename -uid "ADDD5696-254A-92C8-0F1A-1D82029C63FC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialArchFanFinalToothMatrix";
	rename -uid "B390D21C-A940-8ADB-AFC7-F6834BB5BA29";
	setAttr ".re" -type "float2" 517 212 ;
	setAttr ".of" -type "float2" 0.48579407 0.97285461 ;
createNode plusMinusAverage -n "MaterialArchFanFold";
	rename -uid "F4F12EAE-9C4D-A96E-D8DA-43BB9F72BA07";
	setAttr -s 4 ".i1[3]"  -0.073919997;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialArchFanFold0";
	rename -uid "5B0D5D40-7B45-9338-5654-EB9CE7C089B8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialArchFanFold1";
	rename -uid "277523F7-874D-150B-DEB2-EFAD20C3F55F";
	setAttr ".i2" 0.12166;
createNode multDL -n "MaterialArchFanFold2";
	rename -uid "AB4DC8F3-6847-8DD0-C298-F2BCDBA4461F";
	setAttr ".i2" 0.026180000000000002;
createNode plusMinusAverage -n "MaterialArchFanIrregularPatchX";
	rename -uid "CE1CC990-3C45-5AFE-58EA-C7B15974A396";
	setAttr -s 3 ".i1[2]"  -0.35862899;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialArchFanIrregularPatchX0";
	rename -uid "15AAEF22-A543-D26A-6BA2-F4A6E854BF31";
	setAttr ".i2" 3.540101579194042;
createNode multDL -n "MaterialArchFanIrregularPatchX1";
	rename -uid "F9393E00-F64F-72C0-3B85-1689839328B0";
	setAttr ".i2" -0.56069700731265537;
createNode plusMinusAverage -n "MaterialArchFanIrregularPatchY";
	rename -uid "EEC0786B-5E45-A40D-35B1-88B2D06D606E";
	setAttr -s 3 ".i1[2]"  -1.059687257;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialArchFanIrregularPatchY0";
	rename -uid "54BA2B8A-6D4C-564B-9DBC-1CAAC5E411A2";
	setAttr ".i2" 0.28442630007314701;
createNode multDL -n "MaterialArchFanIrregularPatchY1";
	rename -uid "36A1594E-CB44-33D6-4E42-6B921B7BEB4E";
	setAttr ".i2" 1.7957969829002502;
createNode multDL -n "MaterialArchFanIrregularPatchUU";
	rename -uid "A71BA36C-A94A-BB6C-C737-5A9804D855EA";
createNode multDL -n "MaterialArchFanIrregularPatchVV";
	rename -uid "65CAD6DE-E945-60AA-8E0E-FCA39C21F8E6";
createNode plusMinusAverage -n "MaterialArchFanIrregularPatchRadius";
	rename -uid "00CC21E8-F649-C123-B20D-E5BDCF78E0D6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialArchFanIrregularPatchRadius0";
	rename -uid "5E29D799-E446-979D-A2A8-BBBC66CFDDA4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialArchFanIrregularPatchRadius1";
	rename -uid "0E933DB1-2542-A6DA-FEF4-B7A777E4102A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialArchFanFeather";
	rename -uid "A69A8616-9B4A-9BF0-303E-8A8B57D3BD0A";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialArchFanFeather0";
	rename -uid "20F625F7-F246-6B58-BA76-74907BCA2358";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialArchFanFeather1";
	rename -uid "312AA57C-1545-72AD-7E14-5EACB89A082C";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialArchFanFeather2";
	rename -uid "55E3CCAF-C742-017D-D5E8-228A9C4E31BB";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialArchFanFeather3";
	rename -uid "8A132E29-1F40-F0FE-00B1-FF8B80F55071";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialArchFanFuzz";
	rename -uid "42FD5C48-AE46-7924-CC61-1891708A1D2A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialArchFanFuzzMatrix";
	rename -uid "78E3436F-554D-348A-F330-C9ADDE84FFCF";
	setAttr ".re" -type "float2" 1108 141 ;
	setAttr ".of" -type "float2" 0.18583679 0.27667236 ;
	setAttr ".r" -9;
createNode plusMinusAverage -n "MaterialArchFanStem";
	rename -uid "62330EF9-1F4E-2B52-60EA-37A5BACE5C89";
	setAttr -s 2 ".i1[1]"  -0.19;
createNode multDL -n "MaterialArchFanStem0";
	rename -uid "FEA1E3DA-D340-C6E5-F735-378E11547DC3";
	setAttr ".i2" 1;
createNode multDL -n "MaterialArchFanLongFork";
	rename -uid "DE66D4DF-7F4E-68DB-38EB-268C86D8BBE1";
createNode noise -n "MaterialArchFanWander";
	rename -uid "B86A8B8E-144A-AAEC-381B-EABFEB1AABD4";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialArchFanWanderMatrix";
	rename -uid "84861888-8647-15DB-937A-BA92492A7AC6";
	setAttr ".re" -type "float2" 27 5 ;
	setAttr ".of" -type "float2" 0.56871033 0.51092529 ;
createNode plusMinusAverage -n "MaterialArchFanCordAxis";
	rename -uid "E98E23FC-2645-B4A2-CBCF-3EAB154B6EA9";
	setAttr -s 4 ".i1[3]"  0.48800001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialArchFanCordAxis0";
	rename -uid "47C8446D-1D49-BB8D-5B64-0DA4A871B892";
	setAttr ".i2" 1.61;
createNode multDL -n "MaterialArchFanCordAxis1";
	rename -uid "CDA15EC9-5F40-A811-2D14-4386CE9248B2";
	setAttr ".i2" -1.08;
createNode multDL -n "MaterialArchFanCordAxis2";
	rename -uid "300AF568-644D-B623-23D5-FCA2D5F2019C";
	setAttr ".i2" 0.019;
createNode clamp -n "MaterialArchFanThickCordsLimit";
	rename -uid "23D44529-FE46-0D3C-97CE-48A169EEDE3A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialArchFanThickCords";
	rename -uid "33035353-BB40-2251-BFFB-60AC92721123";
	setAttr ".in" 2;
	setAttr -s 72 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.035602632910013199;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.040504273027181625;
	setAttr ".cel[2].ec" -type "float3" 0.69463038 0.69463038 0.69463038 ;
	setAttr ".cel[3].ep" 0.042350348085165024;
	setAttr ".cel[3].ec" -type "float3" 0.92617381 0.92617381 0.92617381 ;
	setAttr ".cel[4].ep" 0.04451470822095871;
	setAttr ".cel[4].ec" -type "float3" 0.59275126 0.59275126 0.59275126 ;
	setAttr ".cel[5].ep" 0.049798294901847839;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.10993319749832153;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.11488840728998184;
	setAttr ".cel[7].ec" -type "float3" 0.58165097 0.58165097 0.58165097 ;
	setAttr ".cel[8].ep" 0.11675465106964111;
	setAttr ".cel[8].ec" -type "float3" 0.77553463 0.77553463 0.77553463 ;
	setAttr ".cel[9].ep" 0.11894267052412033;
	setAttr ".cel[9].ec" -type "float3" 0.49634215 0.49634215 0.49634215 ;
	setAttr ".cel[10].ep" 0.12428399920463562;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.1773620992898941;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.18126140534877777;
	setAttr ".cel[12].ec" -type "float3" 0.53971303 0.53971303 0.53971303 ;
	setAttr ".cel[13].ep" 0.18272997438907623;
	setAttr ".cel[13].ec" -type "float3" 0.71961737 0.71961737 0.71961737 ;
	setAttr ".cel[14].ep" 0.18445174396038055;
	setAttr ".cel[14].ec" -type "float3" 0.46055511 0.46055511 0.46055511 ;
	setAttr ".cel[15].ep" 0.18865488469600677;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.24956279993057251;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.25598102807998657;
	setAttr ".cel[17].ec" -type "float3" 0.5997082 0.5997082 0.5997082 ;
	setAttr ".cel[18].ep" 0.25839826464653015;
	setAttr ".cel[18].ec" -type "float3" 0.79961097 0.79961097 0.79961097 ;
	setAttr ".cel[19].ep" 0.26123228669166565;
	setAttr ".cel[19].ec" -type "float3" 0.511751 0.511751 0.511751 ;
	setAttr ".cel[20].ep" 0.26815062761306763;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.31473740935325623;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.32074305415153503;
	setAttr ".cel[22].ec" -type "float3" 0.54203635 0.54203635 0.54203635 ;
	setAttr ".cel[23].ep" 0.32300490140914917;
	setAttr ".cel[23].ec" -type "float3" 0.72271514 0.72271514 0.72271514 ;
	setAttr ".cel[24].ep" 0.32565674185752869;
	setAttr ".cel[24].ec" -type "float3" 0.46253768 0.46253768 0.46253768 ;
	setAttr ".cel[25].ep" 0.33213034272193909;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.39330554008483887;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.39853048324584961;
	setAttr ".cel[27].ec" -type "float3" 0.61603642 0.61603642 0.61603642 ;
	setAttr ".cel[28].ep" 0.40049830079078674;
	setAttr ".cel[28].ec" -type "float3" 0.82138187 0.82138187 0.82138187 ;
	setAttr ".cel[29].ep" 0.40280541777610779;
	setAttr ".cel[29].ec" -type "float3" 0.52568442 0.52568442 0.52568442 ;
	setAttr ".cel[30].ep" 0.40843749046325684;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.44934952259063721;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.45430552959442139;
	setAttr ".cel[32].ec" -type "float3" 0.69236767 0.69236767 0.69236767 ;
	setAttr ".cel[33].ep" 0.45617207884788513;
	setAttr ".cel[33].ec" -type "float3" 0.92315692 0.92315692 0.92315692 ;
	setAttr ".cel[34].ep" 0.4583604633808136;
	setAttr ".cel[34].ec" -type "float3" 0.59082043 0.59082043 0.59082043 ;
	setAttr ".cel[35].ep" 0.46370264887809753;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.52427536249160767;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.53011918067932129;
	setAttr ".cel[37].ec" -type "float3" 0.53770912 0.53770912 0.53770912 ;
	setAttr ".cel[38].ep" 0.53232014179229736;
	setAttr ".cel[38].ec" -type "float3" 0.71694553 0.71694553 0.71694553 ;
	setAttr ".cel[39].ep" 0.53490054607391357;
	setAttr ".cel[39].ec" -type "float3" 0.45884514 0.45884514 0.45884514 ;
	setAttr ".cel[40].ep" 0.54119974374771118;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.59302657842636108;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.59757989645004272;
	setAttr ".cel[42].ec" -type "float3" 0.67403907 0.67403907 0.67403907 ;
	setAttr ".cel[43].ep" 0.59929478168487549;
	setAttr ".cel[43].ec" -type "float3" 0.89871871 0.89871871 0.89871871 ;
	setAttr ".cel[44].ep" 0.60130536556243896;
	setAttr ".cel[44].ec" -type "float3" 0.57517999 0.57517999 0.57517999 ;
	setAttr ".cel[45].ep" 0.60621345043182373;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.67198389768600464;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.67739653587341309;
	setAttr ".cel[47].ec" -type "float3" 0.643161 0.643161 0.643161 ;
	setAttr ".cel[48].ep" 0.67943501472473145;
	setAttr ".cel[48].ec" -type "float3" 0.857548 0.857548 0.857548 ;
	setAttr ".cel[49].ep" 0.68182504177093506;
	setAttr ".cel[49].ec" -type "float3" 0.54883069 0.54883069 0.54883069 ;
	setAttr ".cel[50].ep" 0.68765944242477417;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.74044346809387207;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.74513113498687744;
	setAttr ".cel[52].ec" -type "float3" 0.5963589 0.5963589 0.5963589 ;
	setAttr ".cel[53].ep" 0.74689656496047974;
	setAttr ".cel[53].ec" -type "float3" 0.79514521 0.79514521 0.79514521 ;
	setAttr ".cel[54].ep" 0.74896645545959473;
	setAttr ".cel[54].ec" -type "float3" 0.50889295 0.50889295 0.50889295 ;
	setAttr ".cel[55].ep" 0.75401937961578369;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.80841720104217529;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.81233763694763184;
	setAttr ".cel[57].ec" -type "float3" 0.54685771 0.54685771 0.54685771 ;
	setAttr ".cel[58].ep" 0.81381416320800781;
	setAttr ".cel[58].ec" -type "float3" 0.72914362 0.72914362 0.72914362 ;
	setAttr ".cel[59].ep" 0.81554526090621948;
	setAttr ".cel[59].ec" -type "float3" 0.46665192 0.46665192 0.46665192 ;
	setAttr ".cel[60].ep" 0.8197711706161499;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.89067059755325317;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.8970179557800293;
	setAttr ".cel[62].ec" -type "float3" 0.66831744 0.66831744 0.66831744 ;
	setAttr ".cel[63].ep" 0.89940851926803589;
	setAttr ".cel[63].ec" -type "float3" 0.89108986 0.89108986 0.89108986 ;
	setAttr ".cel[64].ep" 0.90221124887466431;
	setAttr ".cel[64].ec" -type "float3" 0.57029754 0.57029754 0.57029754 ;
	setAttr ".cel[65].ep" 0.90905314683914185;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.95759493112564087;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.96185648441314697;
	setAttr ".cel[67].ec" -type "float3" 0.53411448 0.53411448 0.53411448 ;
	setAttr ".cel[68].ep" 0.96346145868301392;
	setAttr ".cel[68].ec" -type "float3" 0.7121526 0.7121526 0.7121526 ;
	setAttr ".cel[69].ep" 0.965343177318573;
	setAttr ".cel[69].ec" -type "float3" 0.45577767 0.45577767 0.45577767 ;
	setAttr ".cel[70].ep" 0.96993672847747803;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 1;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialArchFanSideForks";
	rename -uid "7DF4648A-7644-2361-FD74-2CBCF476C9DA";
	setAttr -s 4 ".i1[3]"  -0.061999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialArchFanSideForks0";
	rename -uid "85D34612-F540-8031-E495-168071190B67";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialArchFanSideForks1";
	rename -uid "93C6B16F-8441-8880-E184-B586576396EE";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialArchFanSideForks2";
	rename -uid "767725CB-654C-5170-F341-AF82EECED422";
	setAttr ".i2" 0.021;
createNode clamp -n "MaterialArchFanFineCordsLimit";
	rename -uid "661AA791-844A-889B-4F0F-AA88FF167618";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialArchFanFineCords";
	rename -uid "A35CA4F2-CE45-26EB-7EC8-499562D6000C";
	setAttr ".in" 2;
	setAttr -s 142 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.016983592882752419;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.018926076591014862;
	setAttr ".cel[2].ec" -type "float3" 0.65624571 0.65624571 0.65624571 ;
	setAttr ".cel[3].ep" 0.019657662138342857;
	setAttr ".cel[3].ec" -type "float3" 0.87499422 0.87499422 0.87499422 ;
	setAttr ".cel[4].ep" 0.020515382289886475;
	setAttr ".cel[4].ec" -type "float3" 0.55999631 0.55999631 0.55999631 ;
	setAttr ".cel[5].ep" 0.022609226405620575;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.046963650733232498;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.048733387142419815;
	setAttr ".cel[7].ec" -type "float3" 0.59147763 0.59147763 0.59147763 ;
	setAttr ".cel[8].ep" 0.049399908632040024;
	setAttr ".cel[8].ec" -type "float3" 0.7886368 0.7886368 0.7886368 ;
	setAttr ".cel[9].ep" 0.050181351602077484;
	setAttr ".cel[9].ec" -type "float3" 0.50472754 0.50472754 0.50472754 ;
	setAttr ".cel[10].ep" 0.052088987082242966;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.09213324636220932;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.094015106558799744;
	setAttr ".cel[12].ec" -type "float3" 0.72636306 0.72636306 0.72636306 ;
	setAttr ".cel[13].ep" 0.094723865389823914;
	setAttr ".cel[13].ec" -type "float3" 0.9684841 0.9684841 0.9684841 ;
	setAttr ".cel[14].ep" 0.095554821193218231;
	setAttr ".cel[14].ec" -type "float3" 0.61982983 0.61982983 0.61982983 ;
	setAttr ".cel[15].ep" 0.09758332371711731;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.12353037297725677;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.125658318400383;
	setAttr ".cel[17].ec" -type "float3" 0.69725168 0.69725168 0.69725168 ;
	setAttr ".cel[18].ep" 0.1264597475528717;
	setAttr ".cel[18].ec" -type "float3" 0.92966896 0.92966896 0.92966896 ;
	setAttr ".cel[19].ep" 0.12739937007427216;
	setAttr ".cel[19].ec" -type "float3" 0.59498811 0.59498811 0.59498811 ;
	setAttr ".cel[20].ep" 0.12969312071800232;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.16122403740882874;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.16270594298839569;
	setAttr ".cel[22].ec" -type "float3" 0.59855646 0.59855646 0.59855646 ;
	setAttr ".cel[23].ep" 0.16326408088207245;
	setAttr ".cel[23].ec" -type "float3" 0.79807526 0.79807526 0.79807526 ;
	setAttr ".cel[24].ep" 0.16391842067241669;
	setAttr ".cel[24].ec" -type "float3" 0.51076818 0.51076818 0.51076818 ;
	setAttr ".cel[25].ep" 0.16551582515239716;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.19895221292972565;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.20061662793159485;
	setAttr ".cel[27].ec" -type "float3" 0.68552369 0.68552369 0.68552369 ;
	setAttr ".cel[28].ep" 0.20124347507953644;
	setAttr ".cel[28].ec" -type "float3" 0.91403162 0.91403162 0.91403162 ;
	setAttr ".cel[29].ep" 0.2019784152507782;
	setAttr ".cel[29].ec" -type "float3" 0.58498025 0.58498025 0.58498025 ;
	setAttr ".cel[30].ep" 0.20377252995967865;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.2287386953830719;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.23108507692813873;
	setAttr ".cel[32].ec" -type "float3" 0.58330846 0.58330846 0.58330846 ;
	setAttr ".cel[33].ep" 0.23196877539157867;
	setAttr ".cel[33].ec" -type "float3" 0.77774459 0.77774459 0.77774459 ;
	setAttr ".cel[34].ep" 0.23300483822822571;
	setAttr ".cel[34].ec" -type "float3" 0.49775654 0.49775654 0.49775654 ;
	setAttr ".cel[35].ep" 0.23553405702114105;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.26144853234291077;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.26361760497093201;
	setAttr ".cel[37].ec" -type "float3" 0.58483809 0.58483809 0.58483809 ;
	setAttr ".cel[38].ep" 0.26443454623222351;
	setAttr ".cel[38].ec" -type "float3" 0.77978408 0.77978408 0.77978408 ;
	setAttr ".cel[39].ep" 0.26539230346679688;
	setAttr ".cel[39].ec" -type "float3" 0.49906182 0.49906182 0.49906182 ;
	setAttr ".cel[40].ep" 0.26773041486740112;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.29995253682136536;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.30233621597290039;
	setAttr ".cel[42].ec" -type "float3" 0.60620993 0.60620993 0.60620993 ;
	setAttr ".cel[43].ep" 0.30323395133018494;
	setAttr ".cel[43].ec" -type "float3" 0.80827993 0.80827993 0.80827993 ;
	setAttr ".cel[44].ep" 0.30428647994995117;
	setAttr ".cel[44].ec" -type "float3" 0.51729918 0.51729918 0.51729918 ;
	setAttr ".cel[45].ep" 0.30685588717460632;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.3318677544593811;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.33393454551696777;
	setAttr ".cel[47].ec" -type "float3" 0.69140148 0.69140148 0.69140148 ;
	setAttr ".cel[48].ep" 0.3347129225730896;
	setAttr ".cel[48].ec" -type "float3" 0.92186862 0.92186862 0.92186862 ;
	setAttr ".cel[49].ep" 0.33562552928924561;
	setAttr ".cel[49].ec" -type "float3" 0.58999592 0.58999592 0.58999592 ;
	setAttr ".cel[50].ep" 0.33785337209701538;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.36660957336425781;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.36846902966499329;
	setAttr ".cel[52].ec" -type "float3" 0.68897974 0.68897974 0.68897974 ;
	setAttr ".cel[53].ep" 0.36916932463645935;
	setAttr ".cel[53].ec" -type "float3" 0.91863966 0.91863966 0.91863966 ;
	setAttr ".cel[54].ep" 0.36999037861824036;
	setAttr ".cel[54].ec" -type "float3" 0.58792937 0.58792937 0.58792937 ;
	setAttr ".cel[55].ep" 0.3719947338104248;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.40376931428909302;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.40524548292160034;
	setAttr ".cel[57].ec" -type "float3" 0.71957815 0.71957815 0.71957815 ;
	setAttr ".cel[58].ep" 0.40580147504806519;
	setAttr ".cel[58].ec" -type "float3" 0.95943755 0.95943755 0.95943755 ;
	setAttr ".cel[59].ep" 0.40645328164100647;
	setAttr ".cel[59].ec" -type "float3" 0.61404002 0.61404002 0.61404002 ;
	setAttr ".cel[60].ep" 0.40804451704025269;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.4393332302570343;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.44105762243270874;
	setAttr ".cel[62].ec" -type "float3" 0.66264617 0.66264617 0.66264617 ;
	setAttr ".cel[63].ep" 0.4417070746421814;
	setAttr ".cel[63].ec" -type "float3" 0.88352829 0.88352829 0.88352829 ;
	setAttr ".cel[64].ep" 0.44246849417686462;
	setAttr ".cel[64].ec" -type "float3" 0.56545812 0.56545812 0.56545812 ;
	setAttr ".cel[65].ep" 0.44432726502418518;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.48126906156539917;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.48324784636497498;
	setAttr ".cel[67].ec" -type "float3" 0.57734001 0.57734001 0.57734001 ;
	setAttr ".cel[68].ep" 0.48399311304092407;
	setAttr ".cel[68].ec" -type "float3" 0.76978666 0.76978666 0.76978666 ;
	setAttr ".cel[69].ep" 0.48486685752868652;
	setAttr ".cel[69].ec" -type "float3" 0.49266347 0.49266347 0.49266347 ;
	setAttr ".cel[70].ep" 0.48699983954429626;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.51076966524124146;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.51272034645080566;
	setAttr ".cel[72].ec" -type "float3" 0.54270577 0.54270577 0.54270577 ;
	setAttr ".cel[73].ep" 0.51345497369766235;
	setAttr ".cel[73].ec" -type "float3" 0.72360766 0.72360766 0.72360766 ;
	setAttr ".cel[74].ep" 0.51431632041931152;
	setAttr ".cel[74].ec" -type "float3" 0.46310893 0.46310893 0.46310893 ;
	setAttr ".cel[75].ep" 0.51641899347305298;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.55189740657806396;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.55391216278076172;
	setAttr ".cel[77].ec" -type "float3" 0.68315947 0.68315947 0.68315947 ;
	setAttr ".cel[78].ep" 0.55467098951339722;
	setAttr ".cel[78].ec" -type "float3" 0.91087931 0.91087931 0.91087931 ;
	setAttr ".cel[79].ep" 0.5555606484413147;
	setAttr ".cel[79].ec" -type "float3" 0.58296275 0.58296275 0.58296275 ;
	setAttr ".cel[80].ep" 0.55773240327835083;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.59214389324188232;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.59356945753097534;
	setAttr ".cel[82].ec" -type "float3" 0.55816656 0.55816656 0.55816656 ;
	setAttr ".cel[83].ep" 0.59410631656646729;
	setAttr ".cel[83].ec" -type "float3" 0.74422204 0.74422204 0.74422204 ;
	setAttr ".cel[84].ep" 0.59473580121994019;
	setAttr ".cel[84].ec" -type "float3" 0.47630212 0.47630212 0.47630212 ;
	setAttr ".cel[85].ep" 0.59627246856689453;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.61985254287719727;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.62157732248306274;
	setAttr ".cel[87].ec" -type "float3" 0.60760748 0.60760748 0.60760748 ;
	setAttr ".cel[88].ep" 0.62222695350646973;
	setAttr ".cel[88].ec" -type "float3" 0.81014329 0.81014329 0.81014329 ;
	setAttr ".cel[89].ep" 0.62298852205276489;
	setAttr ".cel[89].ec" -type "float3" 0.51849169 0.51849169 0.51849169 ;
	setAttr ".cel[90].ep" 0.62484771013259888;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.66504395008087158;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.66650712490081787;
	setAttr ".cel[92].ec" -type "float3" 0.72018784 0.72018784 0.72018784 ;
	setAttr ".cel[93].ep" 0.66705822944641113;
	setAttr ".cel[93].ec" -type "float3" 0.96025044 0.96025044 0.96025044 ;
	setAttr ".cel[94].ep" 0.66770434379577637;
	setAttr ".cel[94].ec" -type "float3" 0.61456025 0.61456025 0.61456025 ;
	setAttr ".cel[95].ep" 0.66928160190582275;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.69120502471923828;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.69308346509933472;
	setAttr ".cel[97].ec" -type "float3" 0.54809475 0.54809475 0.54809475 ;
	setAttr ".cel[98].ep" 0.69379091262817383;
	setAttr ".cel[98].ec" -type "float3" 0.73079294 0.73079294 0.73079294 ;
	setAttr ".cel[99].ep" 0.69462031126022339;
	setAttr ".cel[99].ec" -type "float3" 0.46770748 0.46770748 0.46770748 ;
	setAttr ".cel[100].ep" 0.69664508104324341;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.72864264249801636;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.73008865118026733;
	setAttr ".cel[102].ec" -type "float3" 0.53492522 0.53492522 0.53492522 ;
	setAttr ".cel[103].ep" 0.73063325881958008;
	setAttr ".cel[103].ec" -type "float3" 0.71323365 0.71323365 0.71323365 ;
	setAttr ".cel[104].ep" 0.73127174377441406;
	setAttr ".cel[104].ec" -type "float3" 0.45646954 0.45646954 0.45646954 ;
	setAttr ".cel[105].ep" 0.7328304648399353;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.76748049259185791;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.76981616020202637;
	setAttr ".cel[107].ec" -type "float3" 0.62787324 0.62787324 0.62787324 ;
	setAttr ".cel[108].ep" 0.77069586515426636;
	setAttr ".cel[108].ec" -type "float3" 0.83716434 0.83716434 0.83716434 ;
	setAttr ".cel[109].ep" 0.77172720432281494;
	setAttr ".cel[109].ec" -type "float3" 0.5357852 0.5357852 0.5357852 ;
	setAttr ".cel[110].ep" 0.77424490451812744;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.80230516195297241;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.80468249320983887;
	setAttr ".cel[112].ec" -type "float3" 0.55650985 0.55650985 0.55650985 ;
	setAttr ".cel[113].ep" 0.80557781457901001;
	setAttr ".cel[113].ec" -type "float3" 0.74201316 0.74201316 0.74201316 ;
	setAttr ".cel[114].ep" 0.80662757158279419;
	setAttr ".cel[114].ec" -type "float3" 0.47488841 0.47488841 0.47488841 ;
	setAttr ".cel[115].ep" 0.80919015407562256;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.83289176225662231;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.83457458019256592;
	setAttr ".cel[117].ec" -type "float3" 0.62408346 0.62408346 0.62408346 ;
	setAttr ".cel[118].ep" 0.83520835638046265;
	setAttr ".cel[118].ec" -type "float3" 0.83211124 0.83211124 0.83211124 ;
	setAttr ".cel[119].ep" 0.83595138788223267;
	setAttr ".cel[119].ec" -type "float3" 0.53255117 0.53255117 0.53255117 ;
	setAttr ".cel[120].ep" 0.83776533603668213;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.86909782886505127;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.87134164571762085;
	setAttr ".cel[122].ec" -type "float3" 0.66715854 0.66715854 0.66715854 ;
	setAttr ".cel[123].ep" 0.87218672037124634;
	setAttr ".cel[123].ec" -type "float3" 0.88954473 0.88954473 0.88954473 ;
	setAttr ".cel[124].ep" 0.87317746877670288;
	setAttr ".cel[124].ec" -type "float3" 0.56930864 0.56930864 0.56930864 ;
	setAttr ".cel[125].ep" 0.87559616565704346;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.90898030996322632;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.91058015823364258;
	setAttr ".cel[127].ec" -type "float3" 0.71694881 0.71694881 0.71694881 ;
	setAttr ".cel[128].ep" 0.911182701587677;
	setAttr ".cel[128].ec" -type "float3" 0.95593172 0.95593172 0.95593172 ;
	setAttr ".cel[129].ep" 0.91188913583755493;
	setAttr ".cel[129].ec" -type "float3" 0.61179632 0.61179632 0.61179632 ;
	setAttr ".cel[130].ep" 0.91361367702484131;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.94943779706954956;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.95138406753540039;
	setAttr ".cel[132].ec" -type "float3" 0.58208102 0.58208102 0.58208102 ;
	setAttr ".cel[133].ep" 0.95211708545684814;
	setAttr ".cel[133].ec" -type "float3" 0.77610803 0.77610803 0.77610803 ;
	setAttr ".cel[134].ep" 0.95297646522521973;
	setAttr ".cel[134].ec" -type "float3" 0.49670914 0.49670914 0.49670914 ;
	setAttr ".cel[135].ep" 0.95507436990737915;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.98295348882675171;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.98528403043746948;
	setAttr ".cel[137].ec" -type "float3" 0.56080174 0.56080174 0.56080174 ;
	setAttr ".cel[138].ep" 0.98616176843643188;
	setAttr ".cel[138].ec" -type "float3" 0.74773568 0.74773568 0.74773568 ;
	setAttr ".cel[139].ep" 0.987190842628479;
	setAttr ".cel[139].ec" -type "float3" 0.47855082 0.47855082 0.47855082 ;
	setAttr ".cel[140].ep" 0.98970299959182739;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 1;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialArchFanThreadlets";
	rename -uid "FBBEB3AB-7449-5DE9-D0AC-2A801A1589C6";
createNode plusMinusAverage -n "MaterialArchFanDowny";
	rename -uid "88BDDCF1-A448-A673-74F8-8980AD6E8D15";
	setAttr -s 6 ".i1[5]"  0.026000001;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialArchFanDowny0";
	rename -uid "BF4ED257-F041-C06C-FAA2-44B749364552";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialArchFanDowny1";
	rename -uid "38C1FA9B-2F49-5D6C-A69E-648598255FA8";
	setAttr ".i2" 0.69;
createNode multDL -n "MaterialArchFanDowny2";
	rename -uid "8C0DBD6B-8649-756F-9606-C3BF7C8AE811";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialArchFanDowny3";
	rename -uid "7FCC8997-9141-9013-7788-90B8C50FE59F";
	setAttr ".i2" 0.5;
createNode multDL -n "MaterialArchFanDowny4";
	rename -uid "1C86D722-9645-97EC-E60A-1FB92D425ACD";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialArchFanLimited";
	rename -uid "730872FC-BA47-A099-660F-DDBFC1C64AB4";
createNode clamp -n "MaterialArchFanOccupiedLimit";
	rename -uid "34F524D9-044D-424F-E2A6-8FA4606C2109";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialArchFanOccupied";
	rename -uid "3904B0A0-7449-3C62-1BA0-949F57935D10";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.33100000023841858;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.42699998617172241;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialArchFanPaleThreads";
	rename -uid "C3A69A0F-9345-8C61-73E8-3780253741E1";
	setAttr -s 5 ".i1[4]"  0.16;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialArchFanPaleThreads0";
	rename -uid "876DDAB0-2F4A-04D4-C83C-55AEEEB0A8E8";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialArchFanPaleThreads1";
	rename -uid "3F44FCDB-2B45-A703-5596-0F914865DDA0";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialArchFanPaleThreads2";
	rename -uid "C14F1A26-184A-6122-6D0E-49BBA80AEB16";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialArchFanPaleThreads3";
	rename -uid "C6EA0F4F-364B-BCE4-7C71-4C92FA88C1D3";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "MaterialArchFanLifting";
	rename -uid "49E201AD-2241-D89A-281D-F084253B7E79";
	setAttr -s 5 ".i1[4]"  0.059999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialArchFanLifting0";
	rename -uid "424A9861-D543-55B7-5C22-2D8AE57E8FC8";
	setAttr ".i2" 0.15;
createNode multDL -n "MaterialArchFanLifting1";
	rename -uid "16CBF3BF-9B41-9122-8225-2AAB660F8F35";
	setAttr ".i2" 0.645;
createNode multDL -n "MaterialArchFanLifting2";
	rename -uid "8270EF8B-1744-9B25-7B5C-CE839DB2837C";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialArchFanLifting3";
	rename -uid "C3DE7046-314B-D71F-431B-2F857A901EBC";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialArchFanFibreWidth";
	rename -uid "13ABF835-AE48-F4CB-C22C-C28CE6DECFCD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialArchFanFibreWidth0";
	rename -uid "3762F7C0-0C4B-931B-B756-D09681C46F8C";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialArchFanFibreWidth1";
	rename -uid "D48211DA-E941-540C-3765-3BB3EF49E796";
	setAttr ".i2" 0.42;
createNode clamp -n "MaterialArchFanColourInputLimit";
	rename -uid "34FDCE56-8D49-4B9B-2A62-31AFE3AAB1F4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialArchFanReliefInputLimit";
	rename -uid "49F5E94B-DC40-D9A0-455E-0890435A966B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialArchFanFinishInputLimit";
	rename -uid "E07E9480-0747-9EAD-1B30-3FAFED2EDAFB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialArchFanBody";
	rename -uid "B5338E37-884E-B1DC-83B1-BBB1E6F9FD05";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.099898726 0.070360094 0.042311411 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.25818285 0.21223076 0.13843161 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.59720176 0.57112485 0.43965718 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.89626938 0.82278574 0.67954248 ;
createNode ramp -n "MaterialArchFanFinish";
	rename -uid "857E13D0-164B-AE9D-2F1E-6CBF019139D9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.949 0.949 0.949 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.74949998 0.74949998 0.74949998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialArchFanFieldSection";
	rename -uid "33E41CD5-A34B-D460-3540-6CA9E306D8DF";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialArchFan";
	rename -uid "5B326479-5446-E1A2-63FC-19A142DBDDCF";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.144 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 40.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 6.73 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.118 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437999963760376;
	setAttr ".specular_anisotropy" 0.27300000190734863;
	setAttr ".subsurface" 0.12600000202655792;
	setAttr ".subsurface_scale" 0.0316;
	setAttr ".coat" 0.010999999940395355;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [18.3, 8.4, 0.144], \"componentUuid\": \"2257f445-d60f-5cf8-8695-0d2d3f78e3de\", \"composition\": \"Fine fungal threads with loose white tufts\", \"coverageMode\": \"cutout\", \"depthCm\": 0.144, \"digest\": \"331fe95216c0700198e60ce58d2a9286ef704ad274faa18856b0b9b05950ce3b\", \"domain\": \"surfaceHeight\", \"evidence\": \"Thin whitish branching mats sit above the original surface. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Timber fungus\", \"fineMm\": 0.118, \"finish\": \"Ivory to cool grey at the mat edge\", \"heightCm\": 8.4, \"high\": 0.949, \"ior\": 1.438, \"key\": \"ArchFan\", \"largeMm\": 40.5, \"layerUuid\": \"01da638b-910f-5791-ae48-02bf495b9b27\", \"liquid\": false, \"low\": 0.55, \"midMm\": 6.73, \"name\": \"Pale fan at a brick arch\", \"objectUuid\": \"7e3f3f4c-000d-51c5-8cf9-300a8e7d3df7\", \"offset\": 0.19, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"On sheltered arch brick next to a timber bearer\", \"placementRules\": {\"opposite\": null, \"phase\": \"attached\", \"pores\": \"unresolved\", \"position\": [0.19, 0.56, 0.279, 0.55], \"profile\": {\"angle\": -9, \"count\": 14, \"warp\": 0.154}, \"seat\": \"b97c9d7e-2df5-5d70-9c0e-d191b307390d\", \"side\": 1, \"support\": {\"asset\": \"StockBrick\", \"book\": \"Courses\", \"digest\": \"b5ad613303afe66f58968c7f94632ba781b71e21cb80c27ad3ecca40d969699b\", \"kind\": \"support\", \"uuid\": \"cd1b95df-1186-5471-af0b-ae97e80dfae4\"}}, \"process\": \"study_fungus_fan\", \"runs\": 14, \"settings\": {\"anisotropy\": 0.273, \"coat\": 0.011, \"subsurface\": 0.126, \"subsurfaceMm\": 0.316}, \"sources\": [\"https://www.engineshed.scot/building-advice/building-materials/timber/\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Diverging, interlocking sprays above rough brick\", \"tones\": [\"594b3a\", \"8b7f68\", \"cbc7b1\", \"f3ead7\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"d999a5e6-245a-5d76-96ff-366539897e27\", \"warpFraction\": 0.154, \"widthCm\": 18.3}");
createNode bump2d -n "MaterialArchFanImpression";
	rename -uid "8E3EC73D-0546-4C3E-1646-6D8F0EE12334";
	setAttr ".bd" 0.14399999380111694;
createNode shadingEngine -n "MaterialArchFanCasting";
	rename -uid "29C422F3-9F46-96BE-D326-67BD4E5FC790";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "65F3A2B1-694E-F53A-955A-1EA499FBFF26";
createNode polyCube -n "polyCube3";
	rename -uid "42D2E7E8-9B43-1F4C-D6E4-AEB959623978";
	setAttr ".w" 18.3;
	setAttr ".h" 1.848;
	setAttr ".d" 8.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel3";
	rename -uid "BFC1B45F-DB44-F0A9-2F4F-B0B0A25BFAFF";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialArchFanRead";
	rename -uid "01B988BB-044B-093F-DFE9-298BBA260D3E";
createNode ramp -n "MaterialBehindSkirtingBreadth";
	rename -uid "E34D48D1-134B-AC5F-A18A-D18EE4F2AF7C";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBehindSkirtingBreadthFrame";
	rename -uid "E1157344-F34D-8024-5D34-F0A2830E2AB1";
createNode ramp -n "MaterialBehindSkirtingLength";
	rename -uid "431BCC87-5546-F407-C908-A883F016D1C3";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBehindSkirtingLengthFrame";
	rename -uid "B9E1A465-8041-EA75-D080-F2A3FB5A42A8";
createNode noise -n "MaterialBehindSkirtingColourCloud";
	rename -uid "B0E7BF7E-3443-14C7-961B-AD89071B3A0F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBehindSkirtingColourCloudMatrix";
	rename -uid "AD9FA9B3-3D44-1356-3083-B591D0B06CDB";
	setAttr ".re" -type "float2" 6 5 ;
	setAttr ".of" -type "float2" 0.32344055 0.084625244 ;
createNode noise -n "MaterialBehindSkirtingVelour";
	rename -uid "FB907875-784B-AEC0-0F6F-558847FF30BB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBehindSkirtingVelourMatrix";
	rename -uid "9C537086-6044-3C62-5C7C-DD99A4399E07";
	setAttr ".re" -type "float2" 11 8 ;
	setAttr ".of" -type "float2" 0.096542358 0.012420654 ;
createNode noise -n "MaterialBehindSkirtingFinalTooth";
	rename -uid "F4C8AB41-AF4E-9FFD-54FA-99933E031CCF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 26;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBehindSkirtingFinalToothMatrix";
	rename -uid "981F762D-524B-D65B-C49F-FBAF422FFA23";
	setAttr ".re" -type "float2" 25 23 ;
	setAttr ".of" -type "float2" 0.72891235 0.69125366 ;
createNode plusMinusAverage -n "MaterialBehindSkirtingFold";
	rename -uid "46289895-294B-60AE-435D-868A97B340C0";
	setAttr -s 4 ".i1[3]"  -0.044160001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBehindSkirtingFold0";
	rename -uid "F3876724-D349-9AE7-86E0-DCBB0A74C14A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBehindSkirtingFold1";
	rename -uid "DF4E3441-9E46-39FB-7866-A5AA9EFA3234";
	setAttr ".i2" 0.072680000000000008;
createNode multDL -n "MaterialBehindSkirtingFold2";
	rename -uid "2A28F846-A343-1D5F-A05C-ECB72A1A4F31";
	setAttr ".i2" 0.01564;
createNode plusMinusAverage -n "MaterialBehindSkirtingIrregularPatchX";
	rename -uid "F074773A-354D-7370-6EAA-04B4507A9EEF";
	setAttr -s 3 ".i1[2]"  -1.027655482;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBehindSkirtingIrregularPatchX0";
	rename -uid "B2139EBF-6241-8893-FCD2-07B807A25E7C";
	setAttr ".i2" 2.0405055003191661;
createNode multDL -n "MaterialBehindSkirtingIrregularPatchX1";
	rename -uid "335737DA-5F4B-4BB0-A9CE-0AA8AE749DDC";
	setAttr ".i2" 0.035617155994456147;
createNode plusMinusAverage -n "MaterialBehindSkirtingIrregularPatchY";
	rename -uid "FA01E30E-7141-DD13-6283-34A9F5860F8F";
	setAttr -s 3 ".i1[2]"  -0.8157658;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBehindSkirtingIrregularPatchY0";
	rename -uid "1D93F7CD-E146-5374-8B6C-00A7D4DFCB10";
	setAttr ".i2" -0.033242678928159068;
createNode multDL -n "MaterialBehindSkirtingIrregularPatchY1";
	rename -uid "75519709-244C-3072-2CC4-08ADF1D3F6F7";
	setAttr ".i2" 1.904471800297888;
createNode multDL -n "MaterialBehindSkirtingIrregularPatchUU";
	rename -uid "5FE2E1DB-034D-9DB6-D457-548D5952EB39";
createNode multDL -n "MaterialBehindSkirtingIrregularPatchVV";
	rename -uid "3E2D7C5C-B845-D050-3C8A-C2B63B5424DD";
createNode plusMinusAverage -n "MaterialBehindSkirtingIrregularPatchRadius";
	rename -uid "9A47C24D-054B-C9F3-9CB2-8283103BDD96";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBehindSkirtingIrregularPatchRadius0";
	rename -uid "59A2A007-9744-2E66-D15B-F79F7CB5C6D5";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBehindSkirtingIrregularPatchRadius1";
	rename -uid "4B73EC0E-7148-94F4-3264-83A1EF8D808B";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBehindSkirtingFeather";
	rename -uid "8D18F3AC-F843-FDF7-B465-97B64CB5915F";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBehindSkirtingFeather0";
	rename -uid "4A7C07DA-5640-B9EE-B3FB-F58BE4E073CA";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialBehindSkirtingFeather1";
	rename -uid "7461CBC2-5342-6979-96BF-F4B28C33E65D";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialBehindSkirtingFeather2";
	rename -uid "CF0E3C8F-2849-CC7E-7DD2-F289B766DCB4";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialBehindSkirtingFeather3";
	rename -uid "24244C10-F145-8174-1D47-02B3B94338F7";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialBehindSkirtingFuzz";
	rename -uid "028ACB86-854E-E47A-E9C3-199B15B9E6A6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBehindSkirtingFuzzMatrix";
	rename -uid "E31A9A86-1448-52D5-C19C-33B36AA6CE2A";
	setAttr ".re" -type "float2" 464 133 ;
	setAttr ".of" -type "float2" 0.54508972 0.43753052 ;
	setAttr ".r" 1;
createNode plusMinusAverage -n "MaterialBehindSkirtingStem";
	rename -uid "DDD2FE40-584B-A4CE-2DA0-08854DC573A8";
	setAttr -s 2 ".i1[1]"  -0.49599999;
createNode multDL -n "MaterialBehindSkirtingStem0";
	rename -uid "8FB2DD68-E84F-96AE-8EC2-D3BFA091FED4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBehindSkirtingLongFork";
	rename -uid "635D029D-A541-ACAC-9500-8B8AD6EFB0A2";
createNode noise -n "MaterialBehindSkirtingWander";
	rename -uid "091A92DB-C44D-A62C-62ED-F89D4E7D4BAF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBehindSkirtingWanderMatrix";
	rename -uid "9CECA1A2-E14A-1637-CE2B-489E05357663";
	setAttr ".re" -type "float2" 22 9 ;
	setAttr ".of" -type "float2" 0.3473053 0.8180542 ;
createNode plusMinusAverage -n "MaterialBehindSkirtingCordAxis";
	rename -uid "9FD864E0-FF49-7A11-133A-A6B3839B85B8";
	setAttr -s 4 ".i1[3]"  0.48800001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBehindSkirtingCordAxis0";
	rename -uid "5D4283FD-4646-8C27-542D-EEBC166EE6EB";
	setAttr ".i2" 1.61;
createNode multDL -n "MaterialBehindSkirtingCordAxis1";
	rename -uid "D2ECC589-D44E-D2B6-0116-01BF4EE1A1F2";
	setAttr ".i2" -1.08;
createNode multDL -n "MaterialBehindSkirtingCordAxis2";
	rename -uid "518C4DA9-044D-B08C-6A3D-C2B2698689AB";
	setAttr ".i2" 0.019;
createNode clamp -n "MaterialBehindSkirtingThickCordsLimit";
	rename -uid "F0D758FF-6E4F-E91A-46E8-45A28E76C2E9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBehindSkirtingThickCords";
	rename -uid "C8D8D5F3-5A4C-2DAD-2884-74B09822B3B0";
	setAttr ".in" 2;
	setAttr -s 52 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.028987845405936241;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.038143541663885117;
	setAttr ".cel[2].ec" -type "float3" 0.51316118 0.51316118 0.51316118 ;
	setAttr ".cel[3].ep" 0.041591793298721313;
	setAttr ".cel[3].ec" -type "float3" 0.68421495 0.68421495 0.68421495 ;
	setAttr ".cel[4].ep" 0.045634567737579346;
	setAttr ".cel[4].ec" -type "float3" 0.43789756 0.43789756 0.43789756 ;
	setAttr ".cel[5].ep" 0.055503696203231812;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.13161492347717285;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.14076180756092072;
	setAttr ".cel[7].ec" -type "float3" 0.72215647 0.72215647 0.72215647 ;
	setAttr ".cel[8].ep" 0.14420674741268158;
	setAttr ".cel[8].ec" -type "float3" 0.96287531 0.96287531 0.96287531 ;
	setAttr ".cel[9].ep" 0.14824563264846802;
	setAttr ".cel[9].ec" -type "float3" 0.6162402 0.6162402 0.6162402 ;
	setAttr ".cel[10].ep" 0.1581052839756012;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.23718772828578949;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.24429032206535339;
	setAttr ".cel[12].ec" -type "float3" 0.67848706 0.67848706 0.67848706 ;
	setAttr ".cel[13].ep" 0.24696533381938934;
	setAttr ".cel[13].ec" -type "float3" 0.90464938 0.90464938 0.90464938 ;
	setAttr ".cel[14].ep" 0.25010153651237488;
	setAttr ".cel[14].ec" -type "float3" 0.57897562 0.57897562 0.57897562 ;
	setAttr ".cel[15].ep" 0.25775760412216187;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.33084630966186523;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.34015154838562012;
	setAttr ".cel[17].ec" -type "float3" 0.60759962 0.60759962 0.60759962 ;
	setAttr ".cel[18].ep" 0.34365612268447876;
	setAttr ".cel[18].ec" -type "float3" 0.81013286 0.81013286 0.81013286 ;
	setAttr ".cel[19].ep" 0.34776493906974792;
	setAttr ".cel[19].ec" -type "float3" 0.51848501 0.51848501 0.51848501 ;
	setAttr ".cel[20].ep" 0.35779526829719543;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.43118077516555786;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.43989944458007812;
	setAttr ".cel[22].ec" -type "float3" 0.67026681 0.67026681 0.67026681 ;
	setAttr ".cel[23].ep" 0.44318309426307678;
	setAttr ".cel[23].ec" -type "float3" 0.8936891 0.8936891 0.8936891 ;
	setAttr ".cel[24].ep" 0.44703289866447449;
	setAttr ".cel[24].ec" -type "float3" 0.57196105 0.57196105 0.57196105 ;
	setAttr ".cel[25].ep" 0.45643091201782227;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.53985047340393066;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.54923909902572632;
	setAttr ".cel[27].ec" -type "float3" 0.53555405 0.53555405 0.53555405 ;
	setAttr ".cel[28].ep" 0.55277508497238159;
	setAttr ".cel[28].ec" -type "float3" 0.71407211 0.71407211 0.71407211 ;
	setAttr ".cel[29].ep" 0.55692070722579956;
	setAttr ".cel[29].ec" -type "float3" 0.45700613 0.45700613 0.45700613 ;
	setAttr ".cel[30].ep" 0.56704097986221313;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.64389693737030029;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.64961856603622437;
	setAttr ".cel[32].ec" -type "float3" 0.62307054 0.62307054 0.62307054 ;
	setAttr ".cel[33].ep" 0.65177351236343384;
	setAttr ".cel[33].ec" -type "float3" 0.83076072 0.83076072 0.83076072 ;
	setAttr ".cel[34].ep" 0.65429991483688354;
	setAttr ".cel[34].ec" -type "float3" 0.5316869 0.5316869 0.5316869 ;
	setAttr ".cel[35].ep" 0.66046744585037231;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.74632900953292847;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.75171363353729248;
	setAttr ".cel[37].ec" -type "float3" 0.51566982 0.51566982 0.51566982 ;
	setAttr ".cel[38].ep" 0.75374162197113037;
	setAttr ".cel[38].ec" -type "float3" 0.68755972 0.68755972 0.68755972 ;
	setAttr ".cel[39].ep" 0.75611931085586548;
	setAttr ".cel[39].ec" -type "float3" 0.44003823 0.44003823 0.44003823 ;
	setAttr ".cel[40].ep" 0.76192349195480347;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.84227222204208374;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.85048234462738037;
	setAttr ".cel[42].ec" -type "float3" 0.59773171 0.59773171 0.59773171 ;
	setAttr ".cel[43].ep" 0.85357445478439331;
	setAttr ".cel[43].ec" -type "float3" 0.79697561 0.79697561 0.79697561 ;
	setAttr ".cel[44].ep" 0.85719966888427734;
	setAttr ".cel[44].ec" -type "float3" 0.51006436 0.51006436 0.51006436 ;
	setAttr ".cel[45].ep" 0.86604952812194824;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.93127405643463135;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.93930572271347046;
	setAttr ".cel[47].ec" -type "float3" 0.66077507 0.66077507 0.66077507 ;
	setAttr ".cel[48].ep" 0.94233059883117676;
	setAttr ".cel[48].ec" -type "float3" 0.88103336 0.88103336 0.88103336 ;
	setAttr ".cel[49].ep" 0.94587701559066772;
	setAttr ".cel[49].ec" -type "float3" 0.56386137 0.56386137 0.56386137 ;
	setAttr ".cel[50].ep" 0.95453447103500366;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 1;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialBehindSkirtingSideForks";
	rename -uid "CE4BD206-7D46-CF24-D2D6-AA84C306D0ED";
	setAttr -s 4 ".i1[3]"  -0.061999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBehindSkirtingSideForks0";
	rename -uid "A0234F6F-854C-B170-6B13-E0BD255AF6D6";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialBehindSkirtingSideForks1";
	rename -uid "AC225739-4B45-0AB3-7091-98BC9722483B";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialBehindSkirtingSideForks2";
	rename -uid "489B953E-DB4E-6F91-9510-6DB1418A86A0";
	setAttr ".i2" 0.021;
createNode clamp -n "MaterialBehindSkirtingFineCordsLimit";
	rename -uid "1B0E96FB-1443-DD63-9A9B-608077AED214";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBehindSkirtingFineCords";
	rename -uid "1AF7519F-0B47-EEB1-CB0F-01BBF3F8D026";
	setAttr ".in" 2;
	setAttr -s 102 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.025344733148813248;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.02840440534055233;
	setAttr ".cel[2].ec" -type "float3" 0.59033406 0.59033406 0.59033406 ;
	setAttr ".cel[3].ep" 0.029556751251220703;
	setAttr ".cel[3].ec" -type "float3" 0.78711206 0.78711206 0.78711206 ;
	setAttr ".cel[4].ep" 0.030907776206731796;
	setAttr ".cel[4].ec" -type "float3" 0.5037517 0.5037517 0.5037517 ;
	setAttr ".cel[5].ep" 0.034205865114927292;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.075523011386394501;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.078483037650585175;
	setAttr ".cel[7].ec" -type "float3" 0.71173793 0.71173793 0.71173793 ;
	setAttr ".cel[8].ep" 0.079597845673561096;
	setAttr ".cel[8].ec" -type "float3" 0.94898391 0.94898391 0.94898391 ;
	setAttr ".cel[9].ep" 0.080904871225357056;
	setAttr ".cel[9].ec" -type "float3" 0.60734969 0.60734969 0.60734969 ;
	setAttr ".cel[10].ep" 0.084095537662506104;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.12557882070541382;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.12868429720401764;
	setAttr ".cel[12].ec" -type "float3" 0.61449361 0.61449361 0.61449361 ;
	setAttr ".cel[13].ep" 0.12985390424728394;
	setAttr ".cel[13].ec" -type "float3" 0.81932479 0.81932479 0.81932479 ;
	setAttr ".cel[14].ep" 0.13122515380382538;
	setAttr ".cel[14].ec" -type "float3" 0.52436787 0.52436787 0.52436787 ;
	setAttr ".cel[15].ep" 0.13457262516021729;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.1708991527557373;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.17306102812290192;
	setAttr ".cel[17].ec" -type "float3" 0.58220458 0.58220458 0.58220458 ;
	setAttr ".cel[18].ep" 0.17387522757053375;
	setAttr ".cel[18].ec" -type "float3" 0.77627271 0.77627271 0.77627271 ;
	setAttr ".cel[19].ep" 0.17482982575893402;
	setAttr ".cel[19].ec" -type "float3" 0.49681455 0.49681455 0.49681455 ;
	setAttr ".cel[20].ep" 0.17716015875339508;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.22355853021144867;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.22652004659175873;
	setAttr ".cel[22].ec" -type "float3" 0.67367452 0.67367452 0.67367452 ;
	setAttr ".cel[23].ep" 0.22763541340827942;
	setAttr ".cel[23].ec" -type "float3" 0.8982327 0.8982327 0.8982327 ;
	setAttr ".cel[24].ep" 0.22894309461116791;
	setAttr ".cel[24].ec" -type "float3" 0.57486892 0.57486892 0.57486892 ;
	setAttr ".cel[25].ep" 0.23213537037372589;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.26704800128936768;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.26997807621955872;
	setAttr ".cel[27].ec" -type "float3" 0.55649763 0.55649763 0.55649763 ;
	setAttr ".cel[28].ep" 0.27108162641525269;
	setAttr ".cel[28].ec" -type "float3" 0.74199682 0.74199682 0.74199682 ;
	setAttr ".cel[29].ep" 0.27237540483474731;
	setAttr ".cel[29].ec" -type "float3" 0.47487795 0.47487795 0.47487795 ;
	setAttr ".cel[30].ep" 0.27553382515907288;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.32509085536003113;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.32824218273162842;
	setAttr ".cel[32].ec" -type "float3" 0.59829146 0.59829146 0.59829146 ;
	setAttr ".cel[33].ep" 0.329429030418396;
	setAttr ".cel[33].ec" -type "float3" 0.79772198 0.79772198 0.79772198 ;
	setAttr ".cel[34].ep" 0.33082053065299988;
	setAttr ".cel[34].ec" -type "float3" 0.51054204 0.51054204 0.51054204 ;
	setAttr ".cel[35].ep" 0.33421742916107178;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.36714643239974976;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.3691592812538147;
	setAttr ".cel[37].ec" -type "float3" 0.62283832 0.62283832 0.62283832 ;
	setAttr ".cel[38].ep" 0.3699173629283905;
	setAttr ".cel[38].ec" -type "float3" 0.83045113 0.83045113 0.83045113 ;
	setAttr ".cel[39].ep" 0.37080615758895874;
	setAttr ".cel[39].ec" -type "float3" 0.53148872 0.53148872 0.53148872 ;
	setAttr ".cel[40].ep" 0.37297585606575012;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.41772258281707764;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.42051428556442261;
	setAttr ".cel[42].ec" -type "float3" 0.6860348 0.6860348 0.6860348 ;
	setAttr ".cel[43].ep" 0.4215657114982605;
	setAttr ".cel[43].ec" -type "float3" 0.91471308 0.91471308 0.91471308 ;
	setAttr ".cel[44].ep" 0.42279842495918274;
	setAttr ".cel[44].ec" -type "float3" 0.58541638 0.58541638 0.58541638 ;
	setAttr ".cel[45].ep" 0.42580768465995789;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.47206029295921326;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.47453299164772034;
	setAttr ".cel[47].ec" -type "float3" 0.60085803 0.60085803 0.60085803 ;
	setAttr ".cel[48].ep" 0.47546425461769104;
	setAttr ".cel[48].ec" -type "float3" 0.80114406 0.80114406 0.80114406 ;
	setAttr ".cel[49].ep" 0.47655612230300903;
	setAttr ".cel[49].ec" -type "float3" 0.51273221 0.51273221 0.51273221 ;
	setAttr ".cel[50].ep" 0.47922149300575256;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.528603196144104;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.53058713674545288;
	setAttr ".cel[52].ec" -type "float3" 0.61591828 0.61591828 0.61591828 ;
	setAttr ".cel[53].ep" 0.53133434057235718;
	setAttr ".cel[53].ec" -type "float3" 0.82122433 0.82122433 0.82122433 ;
	setAttr ".cel[54].ep" 0.53221035003662109;
	setAttr ".cel[54].ec" -type "float3" 0.52558357 0.52558357 0.52558357 ;
	setAttr ".cel[55].ep" 0.53434890508651733;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.56488943099975586;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.56697827577590942;
	setAttr ".cel[57].ec" -type "float3" 0.54907125 0.54907125 0.54907125 ;
	setAttr ".cel[58].ep" 0.5677649974822998;
	setAttr ".cel[58].ec" -type "float3" 0.732095 0.732095 0.732095 ;
	setAttr ".cel[59].ep" 0.56868737936019897;
	setAttr ".cel[59].ec" -type "float3" 0.46854082 0.46854082 0.46854082 ;
	setAttr ".cel[60].ep" 0.57093906402587891;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.62713176012039185;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.62997066974639893;
	setAttr ".cel[62].ec" -type "float3" 0.67736471 0.67736471 0.67736471 ;
	setAttr ".cel[63].ep" 0.63103985786437988;
	setAttr ".cel[63].ec" -type "float3" 0.90315294 0.90315294 0.90315294 ;
	setAttr ".cel[64].ep" 0.63229340314865112;
	setAttr ".cel[64].ec" -type "float3" 0.57801789 0.57801789 0.57801789 ;
	setAttr ".cel[65].ep" 0.63535350561141968;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.66185116767883301;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.66515332460403442;
	setAttr ".cel[67].ec" -type "float3" 0.56442481 0.56442481 0.56442481 ;
	setAttr ".cel[68].ep" 0.66639703512191772;
	setAttr ".cel[68].ec" -type "float3" 0.7525664 0.7525664 0.7525664 ;
	setAttr ".cel[69].ep" 0.66785508394241333;
	setAttr ".cel[69].ec" -type "float3" 0.48164248 0.48164248 0.48164248 ;
	setAttr ".cel[70].ep" 0.67141455411911011;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.72645550966262817;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.72944843769073486;
	setAttr ".cel[72].ec" -type "float3" 0.64117795 0.64117795 0.64117795 ;
	setAttr ".cel[73].ep" 0.73057562112808228;
	setAttr ".cel[73].ec" -type "float3" 0.85490394 0.85490394 0.85490394 ;
	setAttr ".cel[74].ep" 0.73189711570739746;
	setAttr ".cel[74].ec" -type "float3" 0.54713851 0.54713851 0.54713851 ;
	setAttr ".cel[75].ep" 0.73512321710586548;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.76620954275131226;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.76817947626113892;
	setAttr ".cel[77].ec" -type "float3" 0.59603864 0.59603864 0.59603864 ;
	setAttr ".cel[78].ep" 0.7689213752746582;
	setAttr ".cel[78].ec" -type "float3" 0.79471821 0.79471821 0.79471821 ;
	setAttr ".cel[79].ep" 0.76979118585586548;
	setAttr ".cel[79].ec" -type "float3" 0.50861967 0.50861967 0.50861967 ;
	setAttr ".cel[80].ep" 0.77191454172134399;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.81897413730621338;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.82098054885864258;
	setAttr ".cel[82].ec" -type "float3" 0.57752532 0.57752532 0.57752532 ;
	setAttr ".cel[83].ep" 0.82173621654510498;
	setAttr ".cel[83].ec" -type "float3" 0.77003378 0.77003378 0.77003378 ;
	setAttr ".cel[84].ep" 0.82262217998504639;
	setAttr ".cel[84].ec" -type "float3" 0.4928216 0.4928216 0.4928216 ;
	setAttr ".cel[85].ep" 0.82478487491607666;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.87046164274215698;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.87372589111328125;
	setAttr ".cel[87].ec" -type "float3" 0.64638668 0.64638668 0.64638668 ;
	setAttr ".cel[88].ep" 0.87495529651641846;
	setAttr ".cel[88].ec" -type "float3" 0.86184895 0.86184895 0.86184895 ;
	setAttr ".cel[89].ep" 0.87639665603637695;
	setAttr ".cel[89].ec" -type "float3" 0.55158329 0.55158329 0.55158329 ;
	setAttr ".cel[90].ep" 0.87991529703140259;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.92996758222579956;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.93289041519165039;
	setAttr ".cel[92].ec" -type "float3" 0.6441673 0.6441673 0.6441673 ;
	setAttr ".cel[93].ep" 0.93399125337600708;
	setAttr ".cel[93].ec" -type "float3" 0.8588897 0.8588897 0.8588897 ;
	setAttr ".cel[94].ep" 0.93528181314468384;
	setAttr ".cel[94].ec" -type "float3" 0.54968941 0.54968941 0.54968941 ;
	setAttr ".cel[95].ep" 0.93843245506286621;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.96465796232223511;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.96690022945404053;
	setAttr ".cel[97].ec" -type "float3" 0.63662225 0.63662225 0.63662225 ;
	setAttr ".cel[98].ep" 0.96774470806121826;
	setAttr ".cel[98].ec" -type "float3" 0.84882969 0.84882969 0.84882969 ;
	setAttr ".cel[99].ep" 0.96873486042022705;
	setAttr ".cel[99].ec" -type "float3" 0.54325098 0.54325098 0.54325098 ;
	setAttr ".cel[100].ep" 0.97115182876586914;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 1;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
createNode multDL -n "MaterialBehindSkirtingThreadlets";
	rename -uid "F50FC2F3-A541-1D28-C845-7EA875469D3F";
createNode plusMinusAverage -n "MaterialBehindSkirtingDowny";
	rename -uid "2B348E43-3D4F-3AF3-65ED-F8930E1B404C";
	setAttr -s 6 ".i1[5]"  0.026000001;
	setAttr -s 5 ".i1";
createNode multDL -n "MaterialBehindSkirtingDowny0";
	rename -uid "31082EC3-BD44-FBAD-86D5-CEB4C35A4506";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialBehindSkirtingDowny1";
	rename -uid "A4894A44-7946-4F4A-6561-3BA4612BC013";
	setAttr ".i2" 0.69;
createNode multDL -n "MaterialBehindSkirtingDowny2";
	rename -uid "3BA417DA-6E4F-9EC8-17ED-8CB1D04CA2EB";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialBehindSkirtingDowny3";
	rename -uid "CDFFA40E-5D4A-B1E2-C7E6-8AB77E521970";
	setAttr ".i2" 0.5;
createNode multDL -n "MaterialBehindSkirtingDowny4";
	rename -uid "DD21E7A3-8D47-A59E-68D7-0198E96A8CA4";
	setAttr ".i2" 0.22;
createNode multDL -n "MaterialBehindSkirtingLimited";
	rename -uid "09B6079D-4E41-D1E4-C2F4-3FAC992FFD08";
createNode clamp -n "MaterialBehindSkirtingOccupiedLimit";
	rename -uid "CB82DD99-4947-4AA8-E42A-C8988C6CD60A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBehindSkirtingOccupied";
	rename -uid "8CC8FD6D-C94A-6995-0DD5-4FA485418BA1";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.33100000023841858;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.42699998617172241;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialBehindSkirtingPaleThreads";
	rename -uid "8311FB30-F649-E99C-9C32-ED89A2F79E4F";
	setAttr -s 5 ".i1[4]"  0.16;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBehindSkirtingPaleThreads0";
	rename -uid "C426242B-A448-CE3B-B3A3-8CB461527503";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialBehindSkirtingPaleThreads1";
	rename -uid "51973E11-584D-C2BC-9F31-A590649E3425";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialBehindSkirtingPaleThreads2";
	rename -uid "49B4E653-0D4C-386F-2F84-89B07E609AD6";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialBehindSkirtingPaleThreads3";
	rename -uid "4F134736-BB4C-4336-1811-80A8B4FB2088";
	setAttr ".i2" 0.24;
createNode plusMinusAverage -n "MaterialBehindSkirtingLifting";
	rename -uid "914B5502-E44D-9E7F-3F95-5EA0B9C86BEC";
	setAttr -s 5 ".i1[4]"  0.059999999;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBehindSkirtingLifting0";
	rename -uid "18D44219-8D42-558C-D9A8-099161BF10BD";
	setAttr ".i2" 0.15;
createNode multDL -n "MaterialBehindSkirtingLifting1";
	rename -uid "27CCFB14-8945-BE52-3F22-EA85E2148F63";
	setAttr ".i2" 0.645;
createNode multDL -n "MaterialBehindSkirtingLifting2";
	rename -uid "2EAF993A-ED4B-7DBC-B7C2-EE8748093DD8";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialBehindSkirtingLifting3";
	rename -uid "B0F9024F-2442-7433-2B45-7F804612C6DF";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialBehindSkirtingFibreWidth";
	rename -uid "2E7E0C4D-754A-900A-F783-99B9A43BCB2A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBehindSkirtingFibreWidth0";
	rename -uid "020B4977-4041-3E31-CB74-86BA1D635FC6";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialBehindSkirtingFibreWidth1";
	rename -uid "CE676B8A-9844-C148-7471-F68182472ACC";
	setAttr ".i2" 0.42;
createNode clamp -n "MaterialBehindSkirtingColourInputLimit";
	rename -uid "6ECEC486-8943-9CBF-BE2F-A9B4AF7E485B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBehindSkirtingReliefInputLimit";
	rename -uid "4A990C38-0D43-69A4-E776-6DBFA9D750E3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBehindSkirtingFinishInputLimit";
	rename -uid "64CCA19F-2D4D-55C8-50AB-E0849F05CC29";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBehindSkirtingBody";
	rename -uid "7F029E4B-384B-CB83-5D07-BEB94D292FCA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.051269457 0.042311411 0.038204372 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.17464741 0.13843161 0.12213878 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.41788507 0.3662526 0.31854677 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.78353781 0.73046076 0.65140563 ;
createNode ramp -n "MaterialBehindSkirtingFinish";
	rename -uid "53F051BD-D744-B6F3-E876-FEA141F976C7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.949 0.949 0.949 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.74949998 0.74949998 0.74949998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialBehindSkirtingFieldSection";
	rename -uid "380F93EA-6042-672F-0E74-3F92A51D1D65";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBehindSkirting";
	rename -uid "490F0CFB-2141-C912-52E4-4BA984BFDFE0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.32 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 22.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 5.87 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.197 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437999963760376;
	setAttr ".specular_anisotropy" 0.27300000190734863;
	setAttr ".subsurface" 0.12600000202655792;
	setAttr ".subsurface_scale" 0.0316;
	setAttr ".coat" 0.010999999940395355;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [12.8, 13.2, 0.32], \"componentUuid\": \"85f1eb9b-09de-5f2d-95ff-78044408b39b\", \"composition\": \"Thread mat and pads of pale fibres\", \"coverageMode\": \"cutout\", \"depthCm\": 0.32, \"digest\": \"2095956e835128bd6b775729ed75acf0fbdee870421fa50aae56c46b96ba0bfc\", \"domain\": \"surfaceHeight\", \"evidence\": \"Thin whitish branching mats sit above the original surface. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Timber fungus\", \"fineMm\": 0.197, \"finish\": \"Grey felt and higher ivory knots\", \"heightCm\": 13.2, \"high\": 0.949, \"ior\": 1.438, \"key\": \"BehindSkirting\", \"largeMm\": 22.7, \"layerUuid\": \"dc4a0c9e-2e72-54a2-be25-636600e379db\", \"liquid\": false, \"low\": 0.55, \"midMm\": 5.87, \"name\": \"Cottony growth behind a skirting\", \"objectUuid\": \"cf61db00-f38e-5b23-beb9-804a2fc3fc53\", \"offset\": 0.496, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Dark floor reveal behind painted skirting\", \"placementRules\": {\"opposite\": null, \"phase\": \"soft\", \"pores\": \"unresolved\", \"position\": [0.496, 0.437, 0.49, 0.525], \"profile\": {\"angle\": 1, \"count\": 10, \"warp\": 0.092}, \"seat\": \"77bbd146-8082-5208-8bc3-79274d6b9abf\", \"side\": 1, \"support\": {\"asset\": \"PitchPine\", \"book\": \"Courses\", \"digest\": \"b5ad613303afe66f58968c7f94632ba781b71e21cb80c27ad3ecca40d969699b\", \"kind\": \"support\", \"uuid\": \"c0d7db0b-0297-5e41-9e67-ca16881af9f0\"}}, \"process\": \"study_fungus_fan\", \"runs\": 10, \"settings\": {\"anisotropy\": 0.273, \"coat\": 0.011, \"subsurface\": 0.126, \"subsurfaceMm\": 0.316}, \"sources\": [\"https://www.engineshed.scot/building-advice/building-materials/timber/\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Heavy fan against longitudinal pine grain\", \"tones\": [\"403a37\", \"746862\", \"ada399\", \"e5ded3\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"e9061a3c-67b3-5709-9121-42b739877a18\", \"warpFraction\": 0.092, \"widthCm\": 12.8}");
createNode bump2d -n "MaterialBehindSkirtingImpression";
	rename -uid "E346796C-6B47-2C5A-9DCC-11968E97BB0C";
	setAttr ".bd" 0.31999999284744263;
createNode shadingEngine -n "MaterialBehindSkirtingCasting";
	rename -uid "EF67809A-A041-BD79-F34D-C9837E2579E8";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "EC2BE515-B945-2D04-D8DC-A18C12306651";
createNode polyCube -n "polyCube4";
	rename -uid "D86C2F9E-F543-47E0-B6DE-8A8FAB932887";
	setAttr ".w" 12.8;
	setAttr ".h" 2.8160000000000003;
	setAttr ".d" 13.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel4";
	rename -uid "1E77B750-BE4D-4DB1-3E91-ABB163981365";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBehindSkirtingRead";
	rename -uid "38D7B614-0F4E-0C4F-B8E8-B2B232594D81";
createNode ramp -n "MaterialRustPlateBreadth";
	rename -uid "40C82E18-C945-F57D-2516-9CBC6337224D";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialRustPlateBreadthFrame";
	rename -uid "747A7237-7441-2B0C-DF2E-C9BEAC03764C";
createNode ramp -n "MaterialRustPlateLength";
	rename -uid "0B30BE3F-3A4D-75DC-2CF4-F2B145943A42";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialRustPlateLengthFrame";
	rename -uid "5669736F-E844-BF9E-28A2-EBA976D8AA7F";
createNode noise -n "MaterialRustPlateColourCloud";
	rename -uid "AFE3B3CA-E64E-3A23-AB2E-DC943928D90B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialRustPlateColourCloudMatrix";
	rename -uid "91FEFC0C-2043-8759-C60F-FCBBE82D3459";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.32069397 0.50917053 ;
createNode noise -n "MaterialRustPlateVelour";
	rename -uid "A0C74DA8-B44E-911B-4A8B-B6B6BEC68168";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialRustPlateVelourMatrix";
	rename -uid "BA9B037C-B34C-F540-C365-E9AD2CF41D6A";
	setAttr ".re" -type "float2" 13 7 ;
	setAttr ".of" -type "float2" 0.20056152 0.79040527 ;
createNode noise -n "MaterialRustPlateFinalTooth";
	rename -uid "A6BD2E32-CD46-0A3F-D543-1FB396851D1E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 4;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialRustPlateFinalToothMatrix";
	rename -uid "170F3902-B747-7856-6D10-8DBD75722DBB";
	setAttr ".re" -type "float2" 199 132 ;
	setAttr ".of" -type "float2" 0.90065002 0.56712341 ;
createNode plusMinusAverage -n "MaterialRustPlateFold";
	rename -uid "BB7AC9BA-E34A-D0B3-7D8E-2ABAE6C02B4B";
	setAttr -s 4 ".i1[3]"  -0.088320002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRustPlateFold0";
	rename -uid "938B1338-9140-BD26-DC84-F2BC028A44C9";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRustPlateFold1";
	rename -uid "9AAA6C7D-EE4A-20B0-6FD5-34A04CC674C9";
	setAttr ".i2" 0.14536000000000002;
createNode multDL -n "MaterialRustPlateFold2";
	rename -uid "B9F499D2-0943-FBED-7CBE-7FA299059A9E";
	setAttr ".i2" 0.03128;
createNode plusMinusAverage -n "MaterialRustPlateIrregularPatchX";
	rename -uid "976A6D18-174C-4A6F-DD9C-019B578CC000";
	setAttr -s 3 ".i1[2]"  -1.070474982;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRustPlateIrregularPatchX0";
	rename -uid "C4567058-E64D-B929-8A6B-F499E67F3838";
	setAttr ".i2" 2.1308972857550019;
createNode multDL -n "MaterialRustPlateIrregularPatchX1";
	rename -uid "F405E559-5A42-9157-BF37-B1ABB3D18A06";
	setAttr ".i2" 0.074412572926441309;
createNode plusMinusAverage -n "MaterialRustPlateIrregularPatchY";
	rename -uid "BD7CB4F8-974A-0726-CC11-119A2F55266A";
	setAttr -s 3 ".i1[2]"  -1.5048492;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRustPlateIrregularPatchY0";
	rename -uid "BE625A4E-B24B-3EDB-F0A8-7AA959262AFB";
	setAttr ".i2" -0.092817810378991936;
createNode multDL -n "MaterialRustPlateIrregularPatchY1";
	rename -uid "F5E91C21-F242-2454-1B38-FC831667419E";
	setAttr ".i2" 2.6579543271784463;
createNode multDL -n "MaterialRustPlateIrregularPatchUU";
	rename -uid "12D37899-3C47-E461-AFB4-159BB806B135";
createNode multDL -n "MaterialRustPlateIrregularPatchVV";
	rename -uid "9F72F199-BE41-107A-C7DE-A7AD0B8FE0B7";
createNode plusMinusAverage -n "MaterialRustPlateIrregularPatchRadius";
	rename -uid "279EDF75-3544-7263-853F-D6BEE42C4BA6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRustPlateIrregularPatchRadius0";
	rename -uid "AAF8B0E7-4048-6FC9-C40B-CD9BC538679A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialRustPlateIrregularPatchRadius1";
	rename -uid "F1CCBF4E-164D-AD1E-1F37-1E82979A81FB";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialRustPlateFeather";
	rename -uid "8E6406A2-B54A-0CD6-CD7B-FB9A107D472C";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialRustPlateFeather0";
	rename -uid "5F170963-B948-1746-75E2-9EB2E70741F0";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialRustPlateFeather1";
	rename -uid "83AF4B15-D24B-C162-DEE5-B2ABAE3D7C61";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialRustPlateFeather2";
	rename -uid "E46BEE5A-9844-EEBC-53C4-AFBECBB11086";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialRustPlateFeather3";
	rename -uid "DDE79751-8046-1A0D-8AE7-EB94051D5ACE";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialRustPlateFuzz";
	rename -uid "BF005D6D-574A-17B2-015D-D5A626326FCB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialRustPlateFuzzMatrix";
	rename -uid "8FEADD59-FD4E-215D-E858-0CAA42E171B8";
	setAttr ".re" -type "float2" 568 117 ;
	setAttr ".of" -type "float2" 0.3125 0.067153931 ;
	setAttr ".r" 2;
createNode plusMinusAverage -n "MaterialRustPlateFleshEdge";
	rename -uid "7C08C6BC-F54D-0E03-31E4-57B5750F5BC0";
	setAttr -s 4 ".i1[3]"  0.28999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRustPlateFleshEdge0";
	rename -uid "A1A3C3C4-A040-7BD2-0B4E-5483E35B4961";
	setAttr ".i2" 0.66;
createNode multDL -n "MaterialRustPlateFleshEdge1";
	rename -uid "267AE7FD-7346-3DB4-2644-DFAECE573F04";
	setAttr ".i2" -0.21;
createNode multDL -n "MaterialRustPlateFleshEdge2";
	rename -uid "347A8F1E-594D-3B46-6C3A-6297AF975A2E";
	setAttr ".i2" -0.25;
createNode clamp -n "MaterialRustPlateFoldedLimit";
	rename -uid "D80FACB2-764C-6E64-546F-4088C7E71C37";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRustPlateFolded";
	rename -uid "A1D8A750-A645-3F20-9F3F-688404B5C058";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.52999997 0.52999997 0.52999997 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[2].ep" 0.57999998331069946;
	setAttr ".cel[2].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[3].ep" 0.68000000715255737;
	setAttr ".cel[3].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[4].ep" 0.79000002145767212;
	setAttr ".cel[4].ec" -type "float3" 0.98100001 0.98100001 0.98100001 ;
	setAttr ".cel[5].ep" 0.93000000715255737;
	setAttr ".cel[5].ec" -type "float3" 0.5 0.5 0.5 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.07 0.07 0.07 ;
createNode clamp -n "MaterialRustPlateChannelsLimit";
	rename -uid "C287E8C1-3848-C714-9696-5A8145975F0F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRustPlateChannels";
	rename -uid "39029AF9-9949-EC62-3ACB-62964B417135";
	setAttr ".in" 2;
	setAttr -s 82 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.022811494767665863;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.031489130109548569;
	setAttr ".cel[2].ec" -type "float3" 0.71830827 0.71830827 0.71830827 ;
	setAttr ".cel[3].ep" 0.034757331013679504;
	setAttr ".cel[3].ec" -type "float3" 0.95774436 0.95774436 0.95774436 ;
	setAttr ".cel[4].ep" 0.038589015603065491;
	setAttr ".cel[4].ec" -type "float3" 0.6129564 0.6129564 0.6129564 ;
	setAttr ".cel[5].ep" 0.047942832112312317;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.084063164889812469;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.091924451291561127;
	setAttr ".cel[7].ec" -type "float3" 0.61122352 0.61122352 0.61122352 ;
	setAttr ".cel[8].ep" 0.094885192811489105;
	setAttr ".cel[8].ec" -type "float3" 0.81496465 0.81496465 0.81496465 ;
	setAttr ".cel[9].ep" 0.09835641086101532;
	setAttr ".cel[9].ec" -type "float3" 0.52157742 0.52157742 0.52157742 ;
	setAttr ".cel[10].ep" 0.10683026909828186;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.14800180494785309;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.15743248164653778;
	setAttr ".cel[12].ec" -type "float3" 0.56302112 0.56302112 0.56302112 ;
	setAttr ".cel[13].ep" 0.16098430752754211;
	setAttr ".cel[13].ec" -type "float3" 0.75069481 0.75069481 0.75069481 ;
	setAttr ".cel[14].ep" 0.16514849662780762;
	setAttr ".cel[14].ec" -type "float3" 0.4804447 0.4804447 0.4804447 ;
	setAttr ".cel[15].ep" 0.1753140389919281;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.21181060373783112;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.21901284158229828;
	setAttr ".cel[17].ec" -type "float3" 0.58135372 0.58135372 0.58135372 ;
	setAttr ".cel[18].ep" 0.22172537446022034;
	setAttr ".cel[18].ec" -type "float3" 0.77513832 0.77513832 0.77513832 ;
	setAttr ".cel[19].ep" 0.2249055802822113;
	setAttr ".cel[19].ec" -type "float3" 0.49608853 0.49608853 0.49608853 ;
	setAttr ".cel[20].ep" 0.23266904056072235;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.26573833823204041;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.27632582187652588;
	setAttr ".cel[22].ec" -type "float3" 0.57014853 0.57014853 0.57014853 ;
	setAttr ".cel[23].ep" 0.28031334280967712;
	setAttr ".cel[23].ec" -type "float3" 0.760198 0.760198 0.760198 ;
	setAttr ".cel[24].ep" 0.28498834371566772;
	setAttr ".cel[24].ec" -type "float3" 0.48652673 0.48652673 0.48652673 ;
	setAttr ".cel[25].ep" 0.29640084505081177;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.32466217875480652;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.3341863751411438;
	setAttr ".cel[27].ec" -type "float3" 0.57914859 0.57914859 0.57914859 ;
	setAttr ".cel[28].ep" 0.33777341246604919;
	setAttr ".cel[28].ec" -type "float3" 0.77219814 0.77219814 0.77219814 ;
	setAttr ".cel[29].ep" 0.34197890758514404;
	setAttr ".cel[29].ec" -type "float3" 0.49420679 0.49420679 0.49420679 ;
	setAttr ".cel[30].ep" 0.3522452712059021;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.38503777980804443;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.39519882202148438;
	setAttr ".cel[32].ec" -type "float3" 0.71371406 0.71371406 0.71371406 ;
	setAttr ".cel[33].ep" 0.39902570843696594;
	setAttr ".cel[33].ec" -type "float3" 0.95161879 0.95161879 0.95161879 ;
	setAttr ".cel[34].ep" 0.40351241827011108;
	setAttr ".cel[34].ec" -type "float3" 0.60903603 0.60903603 0.60903603 ;
	setAttr ".cel[35].ep" 0.41446521878242493;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.46177178621292114;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.472359299659729;
	setAttr ".cel[37].ec" -type "float3" 0.72705686 0.72705686 0.72705686 ;
	setAttr ".cel[38].ep" 0.47634679079055786;
	setAttr ".cel[38].ec" -type "float3" 0.96940911 0.96940911 0.96940911 ;
	setAttr ".cel[39].ep" 0.48102179169654846;
	setAttr ".cel[39].ec" -type "float3" 0.62042183 0.62042183 0.62042183 ;
	setAttr ".cel[40].ep" 0.4924342930316925;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.51964408159255981;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.52933359146118164;
	setAttr ".cel[42].ec" -type "float3" 0.69176185 0.69176185 0.69176185 ;
	setAttr ".cel[43].ep" 0.53298288583755493;
	setAttr ".cel[43].ec" -type "float3" 0.92234915 0.92234915 0.92234915 ;
	setAttr ".cel[44].ep" 0.53726136684417725;
	setAttr ".cel[44].ec" -type "float3" 0.59030348 0.59030348 0.59030348 ;
	setAttr ".cel[45].ep" 0.54770588874816895;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.58486390113830566;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.59545141458511353;
	setAttr ".cel[47].ec" -type "float3" 0.72515976 0.72515976 0.72515976 ;
	setAttr ".cel[48].ep" 0.59943890571594238;
	setAttr ".cel[48].ec" -type "float3" 0.96687967 0.96687967 0.96687967 ;
	setAttr ".cel[49].ep" 0.6041138768196106;
	setAttr ".cel[49].ec" -type "float3" 0.61880296 0.61880296 0.61880296 ;
	setAttr ".cel[50].ep" 0.61552637815475464;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.64815390110015869;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.65853530168533325;
	setAttr ".cel[52].ec" -type "float3" 0.57265544 0.57265544 0.57265544 ;
	setAttr ".cel[53].ep" 0.66244518756866455;
	setAttr ".cel[53].ec" -type "float3" 0.76354063 0.76354063 0.76354063 ;
	setAttr ".cel[54].ep" 0.66702914237976074;
	setAttr ".cel[54].ec" -type "float3" 0.488666 0.488666 0.488666 ;
	setAttr ".cel[55].ep" 0.67821943759918213;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.71169739961624146;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.72134590148925781;
	setAttr ".cel[57].ec" -type "float3" 0.57485318 0.57485318 0.57485318 ;
	setAttr ".cel[58].ep" 0.72497975826263428;
	setAttr ".cel[58].ec" -type "float3" 0.76647091 0.76647091 0.76647091 ;
	setAttr ".cel[59].ep" 0.72924011945724487;
	setAttr ".cel[59].ec" -type "float3" 0.4905414 0.4905414 0.4905414 ;
	setAttr ".cel[60].ep" 0.73964041471481323;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.76755291223526001;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.77719634771347046;
	setAttr ".cel[62].ec" -type "float3" 0.55789185 0.55789185 0.55789185 ;
	setAttr ".cel[63].ep" 0.78082829713821411;
	setAttr ".cel[63].ec" -type "float3" 0.74385577 0.74385577 0.74385577 ;
	setAttr ".cel[64].ep" 0.78508639335632324;
	setAttr ".cel[64].ec" -type "float3" 0.47606769 0.47606769 0.47606769 ;
	setAttr ".cel[65].ep" 0.79548126459121704;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.83456480503082275;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.84162688255310059;
	setAttr ".cel[67].ec" -type "float3" 0.58607107 0.58607107 0.58607107 ;
	setAttr ".cel[68].ep" 0.84428662061691284;
	setAttr ".cel[68].ec" -type "float3" 0.78142816 0.78142816 0.78142816 ;
	setAttr ".cel[69].ep" 0.84740489721298218;
	setAttr ".cel[69].ec" -type "float3" 0.50011402 0.50011402 0.50011402 ;
	setAttr ".cel[70].ep" 0.85501724481582642;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.90286612510681152;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.91206079721450806;
	setAttr ".cel[72].ec" -type "float3" 0.56183255 0.56183255 0.56183255 ;
	setAttr ".cel[73].ep" 0.91552376747131348;
	setAttr ".cel[73].ec" -type "float3" 0.74911004 0.74911004 0.74911004 ;
	setAttr ".cel[74].ep" 0.91958373785018921;
	setAttr ".cel[74].ec" -type "float3" 0.47943041 0.47943041 0.47943041 ;
	setAttr ".cel[75].ep" 0.92949485778808594;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.95064467191696167;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.96123218536376953;
	setAttr ".cel[77].ec" -type "float3" 0.5867154 0.5867154 0.5867154 ;
	setAttr ".cel[78].ep" 0.96521967649459839;
	setAttr ".cel[78].ec" -type "float3" 0.78228724 0.78228724 0.78228724 ;
	setAttr ".cel[79].ep" 0.96989470720291138;
	setAttr ".cel[79].ec" -type "float3" 0.50066382 0.50066382 0.50066382 ;
	setAttr ".cel[80].ep" 0.98130720853805542;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 1;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialRustPlateFruitCrustHalf";
	rename -uid "06FA0CD0-4B4D-7C06-D55F-AB9E28B65D6A";
	setAttr -s 2 ".i1[1]"  0;
createNode multDL -n "MaterialRustPlateFruitCrustHalf0";
	rename -uid "82B29D66-F248-7B8C-33C5-ACA3C5B4EF43";
	setAttr ".i2" 0.5;
createNode clamp -n "MaterialRustPlateFruitCrustLimit";
	rename -uid "54DDAEAD-EF4C-EF2E-74C7-76A3C4B615C8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRustPlateFruitCrust";
	rename -uid "675F3FB2-914B-B0E6-C9F5-6DAC30D49B3F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.39550000429153442;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.42250001430511475;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialRustPlateOccupiedLimit";
	rename -uid "E75CACA6-C34A-EA6A-E997-1A8646FAF7CC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRustPlateOccupied";
	rename -uid "451D36D5-DA49-6F82-02FB-0D978BD30556";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.92000001668930054;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialRustPlatePaleSpillLimit";
	rename -uid "16A1AC36-5348-E107-BA87-0AB9ACEDC977";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRustPlatePaleSpill";
	rename -uid "3985CFCA-2048-7060-0234-57AF93CD3A4D";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[2].ep" 0.58700001239776611;
	setAttr ".cel[2].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode plusMinusAverage -n "MaterialRustPlateRustPlate";
	rename -uid "1802D420-1A4C-0EFA-05CB-A09E07B69C6E";
	setAttr -s 5 ".i1[4]"  0.090000004;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialRustPlateRustPlate0";
	rename -uid "91C045A3-4941-6DC1-131D-28A0C7C6679A";
	setAttr ".i2" 0.53;
createNode multDL -n "MaterialRustPlateRustPlate1";
	rename -uid "FA77A97D-C34F-DA5E-40CB-329E2F57115E";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialRustPlateRustPlate2";
	rename -uid "FEE5A92A-5444-D46C-2CB8-5EB6255C6BB5";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialRustPlateRustPlate3";
	rename -uid "25FB50DC-0B4B-41D4-FFC4-2482AE7B79CA";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialRustPlateThickPlate";
	rename -uid "25A76141-664C-D5E9-817A-B89E6EFD70AA";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialRustPlateThickPlate0";
	rename -uid "56624D9A-1B4C-BD7B-FC1D-529AB25BABC5";
	setAttr ".i2" 0.59;
createNode multDL -n "MaterialRustPlateThickPlate1";
	rename -uid "AC0BBEF7-7946-5D95-0BE0-20B4CA9C085D";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialRustPlateThickPlate2";
	rename -uid "917D8C0E-3249-8F7B-2214-3590F1678C30";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "MaterialRustPlateOrangeDust";
	rename -uid "1C8FBC35-BF4F-DA45-B245-C2ABDF0432FB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialRustPlateOrangeDust0";
	rename -uid "D671F461-C040-4099-2CDE-9C904174925D";
	setAttr ".i2" 0.59;
createNode multDL -n "MaterialRustPlateOrangeDust1";
	rename -uid "F0333A57-3549-02CE-CBBC-9A93F3F1E025";
	setAttr ".i2" 0.41;
createNode clamp -n "MaterialRustPlateColourInputLimit";
	rename -uid "EEC1E760-5541-F3CF-D33E-4E9437AFFD20";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialRustPlateReliefInputLimit";
	rename -uid "3C416211-DA45-9FCD-3A08-60BAC8612598";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialRustPlateFinishInputLimit";
	rename -uid "9B324851-8E45-6F38-8D4D-7BBDB4E23366";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialRustPlateBody";
	rename -uid "F73443E6-864A-D9DE-EB3E-F792AB99895E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.063010015 0.0069954102 0.0018211619 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.28744084 0.033104766 0.0069954102 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.59720176 0.12743768 0.01850022 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.90466118 0.72305512 0.44520119 ;
createNode ramp -n "MaterialRustPlateFinish";
	rename -uid "74AB3CA4-334E-4D27-E420-25984B59FA73";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.61799997 0.61799997 0.61799997 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.47400001 0.47400001 0.47400001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
createNode ramp -n "MaterialRustPlateFieldSection";
	rename -uid "1529C8EF-CD43-BB02-8AAE-AB8C976CAA3A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialRustPlate";
	rename -uid "58104F58-0745-37A6-BB71-D794EC771E6C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 19.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.607 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 51 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 7.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.24 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4129999876022339;
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".subsurface" 0.30500000715255737;
	setAttr ".subsurface_scale" 0.084;
	setAttr ".coat" 0.059000000357627869;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [19.1, 14.2, 0.607], \"componentUuid\": \"522de2a8-917a-5cff-b463-a1ba22c50c83\", \"composition\": \"Folded rusty centre with an uneven pale edge\", \"coverageMode\": \"cutout\", \"depthCm\": 0.607, \"digest\": \"8de3d4a46e6abc62fae8af85515948b67008fd74f7c225d840fa0e3994d7480c\", \"domain\": \"surfaceHeight\", \"evidence\": \"Reddish plate with light margins. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Timber fungus\", \"fineMm\": 0.24, \"finish\": \"Oxblood brown dust and warm cream folds\", \"heightCm\": 14.2, \"high\": 0.618, \"ior\": 1.413, \"key\": \"RustPlate\", \"largeMm\": 51, \"layerUuid\": \"ed5d6f37-0b72-56e7-b127-7598a86de866\", \"liquid\": false, \"low\": 0.33, \"midMm\": 7.3, \"name\": \"Reddish fungal plate, raised cream rim\", \"objectUuid\": \"3782ae12-ad83-58fc-b493-0b0d120db476\", \"offset\": 0.482, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Over damp timber, just above the footing\", \"placementRules\": {\"opposite\": null, \"phase\": \"attached\", \"pores\": \"unresolved\", \"position\": [0.482, 0.583, 0.469, 0.376], \"profile\": {\"angle\": 2, \"count\": 16, \"warp\": 0.184}, \"seat\": \"537bc8cb-424d-5c8d-adf3-a1b94fa3ce15\", \"side\": 1, \"support\": {\"asset\": \"RottenWood\", \"book\": \"Ground\", \"digest\": \"5a9404a2c26d103fc78dcd5cf8be991e7986e1712097a61218908c37e988147e\", \"kind\": \"support\", \"uuid\": \"04f6e438-74a0-5fda-aa86-fd8d75eefacc\"}}, \"process\": \"study_fungus_plate\", \"runs\": 16, \"settings\": {\"anisotropy\": 0.14, \"coat\": 0.059, \"subsurface\": 0.305, \"subsurfaceMm\": 0.84}, \"sources\": [\"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Rugose centre and a thicker outer lip\", \"tones\": [\"471406\", \"923314\", \"cb6425\", \"f4ddb2\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"861f77f5-ab52-5bed-ac4d-1691de3b1046\", \"warpFraction\": 0.184, \"widthCm\": 19.1}");
createNode bump2d -n "MaterialRustPlateImpression";
	rename -uid "E7AC0B38-3341-F3EB-2033-D58D2BC168DE";
	setAttr ".bd" 0.60699999332427979;
createNode shadingEngine -n "MaterialRustPlateCasting";
	rename -uid "B49AE957-A341-B5E6-4BDC-86B4676CBB83";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "EF41EB81-0A49-DAC6-86C8-65B457A82DD6";
createNode polyCube -n "polyCube5";
	rename -uid "0F6F33EB-0948-F176-9E3A-5889470AD102";
	setAttr ".w" 19.1;
	setAttr ".h" 3.1239999999999997;
	setAttr ".d" 14.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel5";
	rename -uid "6C9D2DE0-7044-B068-F7AD-63AB6FE3C546";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialRustPlateRead";
	rename -uid "8677CD7B-A343-A9E3-692A-2C9B7E70D338";
createNode ramp -n "MaterialLedgerMouldBreadth";
	rename -uid "86E15BBC-E644-DB3C-5FE7-6898BC60D7E4";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialLedgerMouldBreadthFrame";
	rename -uid "917E0E31-1E42-17A4-D4E5-5D91EFE35157";
createNode ramp -n "MaterialLedgerMouldLength";
	rename -uid "4EAFAB20-3B4C-35B5-2678-96BC7531EC56";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialLedgerMouldLengthFrame";
	rename -uid "46F2049B-1746-89B2-810F-25B178984B19";
createNode noise -n "MaterialLedgerMouldColourCloud";
	rename -uid "3A7A670C-C94C-43E8-775A-D0A456DCED6A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLedgerMouldColourCloudMatrix";
	rename -uid "4B1C8FA1-6F4E-C3EC-997F-3EB12992F682";
	setAttr ".re" -type "float2" 2 5 ;
	setAttr ".of" -type "float2" 0.67036438 0.57202148 ;
createNode noise -n "MaterialLedgerMouldVelour";
	rename -uid "6505677A-6E49-2C55-4DA1-FC9274112008";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 3;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerMouldVelourMatrix";
	rename -uid "0EDF804C-0545-6FB7-E653-C4ABE2FEA084";
	setAttr ".re" -type "float2" 5 8 ;
	setAttr ".of" -type "float2" 0.18804932 0.44325256 ;
createNode noise -n "MaterialLedgerMouldFinalTooth";
	rename -uid "5D1232B9-F24C-C48F-6F09-9BA7A4A1DCC7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerMouldFinalToothMatrix";
	rename -uid "AD0792F4-FD40-D4D4-FD43-118885DE0B2B";
	setAttr ".re" -type "float2" 322 643 ;
	setAttr ".of" -type "float2" 0.21891785 0.38543701 ;
createNode plusMinusAverage -n "MaterialLedgerMouldFold";
	rename -uid "B6E31B12-9A4F-21F8-570C-9BB982900C48";
	setAttr -s 4 ".i1[3]"  -0.081600003;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerMouldFold0";
	rename -uid "E9170C11-444F-E965-B896-93A802A499A3";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerMouldFold1";
	rename -uid "4348873F-8A49-D182-EDEC-7E9D0A78A379";
	setAttr ".i2" 0.1343;
createNode multDL -n "MaterialLedgerMouldFold2";
	rename -uid "1240C18E-CC41-E307-D734-12A8518B1B25";
	setAttr ".i2" 0.028900000000000006;
createNode plusMinusAverage -n "MaterialLedgerMouldIrregularPatchX";
	rename -uid "F8A32530-0742-66C6-E3E2-9BA0CF07B878";
	setAttr -s 3 ".i1[2]"  -1.36690652;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerMouldIrregularPatchX0";
	rename -uid "5F992A77-D045-1CD3-BF21-6BB7F633BB65";
	setAttr ".i2" 2.3980815347721824;
createNode multDL -n "MaterialLedgerMouldIrregularPatchX1";
	rename -uid "4E33D3DD-414E-E508-92D5-F5ADF0A23A70";
createNode plusMinusAverage -n "MaterialLedgerMouldIrregularPatchY";
	rename -uid "14F6C401-8D41-F4DC-C674-3EBD23993EBD";
	setAttr -s 3 ".i1[2]"  -0.69999999;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerMouldIrregularPatchY0";
	rename -uid "D2AFA2FD-AD43-6E26-AADE-10A49D9C3FDB";
createNode multDL -n "MaterialLedgerMouldIrregularPatchY1";
	rename -uid "25350546-EB41-ABAC-B50B-F7BED10B86C1";
	setAttr ".i2" 2.4390243902439024;
createNode multDL -n "MaterialLedgerMouldIrregularPatchUU";
	rename -uid "4227C4A1-A24D-1A29-39C3-F78A0D34A70C";
createNode multDL -n "MaterialLedgerMouldIrregularPatchVV";
	rename -uid "A1F87C28-5042-69BB-023B-4CA3A61A0ECA";
createNode plusMinusAverage -n "MaterialLedgerMouldIrregularPatchRadius";
	rename -uid "174F1B2B-844E-2261-7A6F-7D9721B21370";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerMouldIrregularPatchRadius0";
	rename -uid "43728B84-234C-0DC2-C4AF-5DA99BFA3AE8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerMouldIrregularPatchRadius1";
	rename -uid "5D6F70FC-C940-71EE-A905-89A357912273";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialLedgerMouldFeather";
	rename -uid "1A3A5D89-974E-27DC-F006-1D8F721F8108";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLedgerMouldFeather0";
	rename -uid "D9537F56-8E48-2947-325A-169E23034372";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialLedgerMouldFeather1";
	rename -uid "47279FAE-B74A-D233-DBC1-009C2D6E032A";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialLedgerMouldFeather2";
	rename -uid "5EC4CACC-F14F-96EF-0D60-C2A4ED05A976";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialLedgerMouldFeather3";
	rename -uid "30ED58F2-5B4C-3B12-BC9A-EA8EAB674343";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialLedgerMouldFuzz";
	rename -uid "D1727815-1E41-F0BD-C4A4-7291E346C049";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerMouldFuzzMatrix";
	rename -uid "DB05931B-8342-122F-F4C8-8693FD515F0D";
	setAttr ".re" -type "float2" 230 143 ;
	setAttr ".of" -type "float2" 0.44523621 0.22810364 ;
createNode noise -n "MaterialLedgerMouldColony";
	rename -uid "FA00910D-3540-F924-B458-20844FC3E690";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 5;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerMouldColonyMatrix";
	rename -uid "8758B7BF-9442-BE14-98C2-FF93EFE73C4E";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.66307068 0.33676147 ;
createNode noise -n "MaterialLedgerMouldSupportTooth";
	rename -uid "45641D80-EB47-7BEA-599B-6F813F72B828";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLedgerMouldSupportToothMatrix";
	rename -uid "48B8E78B-AB4C-1123-3A4C-2BAA505A75E4";
	setAttr ".re" -type "float2" 7 2 ;
	setAttr ".of" -type "float2" 0.84970093 0.18669128 ;
createNode plusMinusAverage -n "MaterialLedgerMouldCaught";
	rename -uid "9F13079A-3543-6ED6-830B-05AD9ADDF172";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerMouldCaught0";
	rename -uid "0C987EB0-0F44-F80D-E091-B682B1CEBA17";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialLedgerMouldCaught1";
	rename -uid "139ED3D0-EC46-3CC5-3B1F-509A11CAC040";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialLedgerMouldCaught2";
	rename -uid "176675A8-5546-2886-31B7-B88CCFE81E8D";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialLedgerMouldIsland";
	rename -uid "D0D537C2-4747-35CA-0044-A08F1562BF8F";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerMouldIsland0";
	rename -uid "7B1DC543-E041-036C-125A-F2A04EECAC18";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialLedgerMouldIsland1";
	rename -uid "D10AF2AB-EA42-DDCA-C035-728B5634A2D2";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialLedgerMouldIsland2";
	rename -uid "E268114A-D044-AFB5-FBAE-FBB7906764B7";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialLedgerMouldFilament";
	rename -uid "01C2FD34-FE41-9737-CB2F-E3BDBF88268D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerMouldFilamentMatrix";
	rename -uid "21D75555-7647-3A19-3D62-67A6ED78E9BB";
	setAttr ".re" -type "float2" 73 37 ;
	setAttr ".of" -type "float2" 0.43058777 0.6955719 ;
	setAttr ".r" 21;
createNode plusMinusAverage -n "MaterialLedgerMouldTuft";
	rename -uid "0D3D713B-6347-E404-7CBF-1DB3E26D6FF4";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerMouldTuft0";
	rename -uid "99F1C0EC-7740-2AD6-AEE9-E18901281972";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialLedgerMouldTuft1";
	rename -uid "4675A38D-BC47-8E2B-4D6A-488FB7D3BB0F";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialLedgerMouldTuft2";
	rename -uid "7CC425FD-9245-AE97-2F51-92B6BC6BB163";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialLedgerMouldBunches";
	rename -uid "79AA9CF7-534B-0773-2763-0681D3D9D933";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerMouldBunches0";
	rename -uid "94D71E8B-574A-C8F5-5D9B-F6A468BB59E2";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialLedgerMouldBunches1";
	rename -uid "84E2B21E-AE47-8DB3-E01B-2AB4FA2E111A";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialLedgerMouldBunches2";
	rename -uid "4949C1AC-9A48-C4AD-711E-BEBC3A8D5F32";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialLedgerMouldSpots";
	rename -uid "41D1268D-EC4F-BFC2-EA4B-2288AA125C47";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerMouldSpots0";
	rename -uid "9647965C-9B43-D41C-B412-A38177CFFC28";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialLedgerMouldSpots1";
	rename -uid "525F6217-E547-2FA3-9067-66A984DE2C1B";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialLedgerMouldSpots2";
	rename -uid "4B6BB897-C64E-CECD-DE73-3F8106E6EE25";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialLedgerMouldVariegation";
	rename -uid "336A1A6F-5745-A5A7-D882-6B85D5B3E1FE";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLedgerMouldVariegation0";
	rename -uid "FC908E4C-0042-6E02-3B73-2E939109A752";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialLedgerMouldVariegation1";
	rename -uid "139146E5-EF4C-2CF1-F1EF-79AF8AF7A556";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialLedgerMouldVariegation2";
	rename -uid "7C270122-0E43-ECCF-2CD6-2CABBF310BDC";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialLedgerMouldVariegation3";
	rename -uid "80146DCF-B445-5E5E-F9EB-7188FFAE4F8F";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialLedgerMouldAdhering";
	rename -uid "A2C2C29D-D042-92BA-E90D-BA974CD4F7F9";
createNode clamp -n "MaterialLedgerMouldOccupiedLimit";
	rename -uid "E72CA0D2-9A49-067B-13CA-71B6DDAF391B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerMouldOccupied";
	rename -uid "419A2DE3-6747-A085-6DA4-AE98FC55BCFC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.23600000143051147;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.34999999403953552;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialLedgerMouldColourInputLimit";
	rename -uid "53379F84-6E42-5298-CB65-E89C35E91CA7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialLedgerMouldReliefInputLimit";
	rename -uid "579C3DC0-E84C-8EE3-63FC-3499282A756E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialLedgerMouldFinishInputLimit";
	rename -uid "DD3E59DB-D246-DE7B-0953-1993CDF993D5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerMouldBody";
	rename -uid "41D688AB-1E4D-4F4B-00F1-BCAB8F4A405B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.027320892 0.033104766 0.01850022 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.063010015 0.086500458 0.039546236 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.16513219 0.2195262 0.11697067 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.39157248 0.45641103 0.3277781 ;
createNode ramp -n "MaterialLedgerMouldFinish";
	rename -uid "44F934D7-7E4D-E7B8-520E-D3A19AA3CE4E";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.94599998 0.94599998 0.94599998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.76800001 0.76800001 0.76800001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
createNode ramp -n "MaterialLedgerMouldFieldSection";
	rename -uid "0441968E-8547-AE72-1E5D-1E9A1E91DBA7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialLedgerMould";
	rename -uid "D3888074-F64A-4CC4-87E7-D6B639808CA9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 4.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 10.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.059399999999999994 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 20.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.143 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4570000171661377;
	setAttr ".specular_anisotropy" 0.061000000685453415;
	setAttr ".subsurface" 0.068999998271465302;
	setAttr ".subsurface_scale" 0.023200000000000002;
	setAttr ".coat" 0.0020000000949949026;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [4.6, 10.3, 0.059399999999999994], \"componentUuid\": \"b219098b-aff4-5c16-8d3b-35e7e21d1e6c\", \"composition\": \"Powdery surface above linen threads\", \"coverageMode\": \"cutout\", \"depthCm\": 0.059399999999999994, \"digest\": \"db89f32dc25552c21c3951319d9a2120a4ba0b317ff2f8316fd8c6e402d231d9\", \"domain\": \"surfaceHeight\", \"evidence\": \"A thin or diffuse powdery surface. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.143, \"finish\": \"Pale grey-green dust over the foot of the cloth\", \"heightCm\": 10.3, \"high\": 0.946, \"ior\": 1.457, \"key\": \"LedgerMould\", \"largeMm\": 20.1, \"layerUuid\": \"9f199e64-c1c4-5c6c-bf46-9df0bc8e8755\", \"liquid\": false, \"low\": 0.59, \"midMm\": 3.1, \"name\": \"Ledger spine, loose green mould\", \"objectUuid\": \"94319157-f5c5-5158-9af8-0a80c8657b82\", \"offset\": 0.57, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Folded case spine at the foot of a ledger\", \"placementRules\": {\"opposite\": null, \"phase\": \"dry\", \"pores\": \"unresolved\", \"position\": [0.57, 0.287, 0.417, 0.41], \"profile\": {\"angle\": 0, \"aspect\": 1.33, \"count\": 7, \"fibre\": 8.31, \"fray\": 0.057, \"threshold\": 0.293, \"warp\": 0.17}, \"seat\": \"6564aa65-0c74-579b-acbb-098bc2f5f518\", \"side\": 1, \"support\": {\"asset\": \"BookLinen\", \"book\": \"Linen\", \"digest\": \"c0d92aa5161ed617cd8ad4d1e09a78c558e2d45c643f42720ba1fb2d5b3d1adc\", \"kind\": \"support\", \"uuid\": \"2a4bcefa-9433-5a29-a460-2b9b47a407d3\"}}, \"process\": \"study_fungus_powder\", \"runs\": 7, \"settings\": {\"anisotropy\": 0.061, \"coat\": 0.002, \"subsurface\": 0.069, \"subsurfaceMm\": 0.232}, \"sources\": [\"https://www.archives.gov/preservation/conservation/mold-prevention.html\", \"https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/textiles-costumes.html\"], \"structure\": \"Faint islands follow linen\", \"tones\": [\"2e3325\", \"475338\", \"718160\", \"a8b49b\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"38def68b-ab4d-5f08-81be-0c463a0a4ebe\", \"warpFraction\": 0.17, \"widthCm\": 4.6}");
createNode bump2d -n "MaterialLedgerMouldImpression";
	rename -uid "BB2E8C06-724D-BFF1-C91F-EDBD0DF251A4";
	setAttr ".bd" 0.059399999678134918;
createNode shadingEngine -n "MaterialLedgerMouldCasting";
	rename -uid "D941FF61-0743-1D5F-C93F-A5B0BD3D24EA";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "061E5143-544C-C970-A901-A18FC3C0049A";
createNode polyCube -n "polyCube6";
	rename -uid "E6C68FD2-9248-A12F-17B8-E1BEE11B7B07";
	setAttr ".w" 4.6;
	setAttr ".h" 1.012;
	setAttr ".d" 10.3;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel6";
	rename -uid "C311889C-2E48-74E5-773D-9FAB0B712A6B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialLedgerMouldRead";
	rename -uid "EA36B56E-2741-E2D4-D25E-5D85CB6DB963";
createNode ramp -n "MaterialStairBloomBreadth";
	rename -uid "346DFAFA-2145-2325-CBED-C98448A97E90";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialStairBloomBreadthFrame";
	rename -uid "365C1A6C-C54F-3453-9DE1-B7B3754C8124";
createNode ramp -n "MaterialStairBloomLength";
	rename -uid "1009A080-E749-53E4-041C-0685E4D4F68E";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialStairBloomLengthFrame";
	rename -uid "8008D75F-4F4E-6AAE-F931-229CD0341B99";
createNode noise -n "MaterialStairBloomColourCloud";
	rename -uid "C54D4077-DF44-BC1A-C355-8CA293CCC9E1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialStairBloomColourCloudMatrix";
	rename -uid "B552EDD1-FD44-B263-DB1F-8AB9B430C8AD";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.83627319 0.76959229 ;
createNode noise -n "MaterialStairBloomVelour";
	rename -uid "9BEFFC5B-7448-2CAE-570B-27B12F66D01E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 5;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialStairBloomVelourMatrix";
	rename -uid "BB68259B-314D-3324-98F7-A6BFF87737C5";
	setAttr ".re" -type "float2" 5 3 ;
	setAttr ".of" -type "float2" 0.34867859 0.41215515 ;
createNode noise -n "MaterialStairBloomFinalTooth";
	rename -uid "1BB9B87D-2146-9538-BE34-43B409B6F422";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialStairBloomFinalToothMatrix";
	rename -uid "8E9DBBE0-F247-89E6-FBAB-ED8B3AA78333";
	setAttr ".re" -type "float2" 591 430 ;
	setAttr ".of" -type "float2" 0.58787537 0.49371338 ;
createNode plusMinusAverage -n "MaterialStairBloomFold";
	rename -uid "12AF7727-5D47-A3DA-D0D8-26A2E8E490D2";
	setAttr -s 4 ".i1[3]"  -0.098399997;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialStairBloomFold0";
	rename -uid "4571CA4F-D340-2EEF-9B02-B4A3FEDB49CC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialStairBloomFold1";
	rename -uid "F2D39A0C-A649-C24B-97CE-10AEF17367FE";
	setAttr ".i2" 0.16195;
createNode multDL -n "MaterialStairBloomFold2";
	rename -uid "A809C7E5-C142-0553-C2FB-989659441C3E";
	setAttr ".i2" 0.03485;
createNode plusMinusAverage -n "MaterialStairBloomIrregularPatchX";
	rename -uid "1FDD8703-D54D-A3CD-9C48-8EBACEA643C8";
	setAttr -s 3 ".i1[2]"  -0.88707924;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialStairBloomIrregularPatchX0";
	rename -uid "51A27274-954B-1677-2E21-3F8F6EA4ABAD";
	setAttr ".i2" 3.5645946070547425;
createNode multDL -n "MaterialStairBloomIrregularPatchX1";
	rename -uid "6DA40E6A-8244-2DB5-1240-84853A4C8B07";
	setAttr ".i2" 0.37465399020664319;
createNode plusMinusAverage -n "MaterialStairBloomIrregularPatchY";
	rename -uid "5D95D2EC-9840-B7DC-C46B-D49AA6B57CCE";
	setAttr -s 3 ".i1[2]"  -0.97649425;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialStairBloomIrregularPatchY0";
	rename -uid "122AA491-D447-5335-9111-62B7C28B2DC0";
	setAttr ".i2" -0.19005175139573355;
createNode multDL -n "MaterialStairBloomIrregularPatchY1";
	rename -uid "369A552E-BA4C-D39E-32EA-77A02A73ECB4";
	setAttr ".i2" 1.8082216279423149;
createNode multDL -n "MaterialStairBloomIrregularPatchUU";
	rename -uid "16A12C68-6A4C-5AC3-1550-7CAE332EC875";
createNode multDL -n "MaterialStairBloomIrregularPatchVV";
	rename -uid "315F704B-714B-D8B6-6537-DBA5CFCC1E91";
createNode plusMinusAverage -n "MaterialStairBloomIrregularPatchRadius";
	rename -uid "6ACCDAD0-D74D-C4B8-77DF-D583C63F184B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialStairBloomIrregularPatchRadius0";
	rename -uid "5F41FFEB-624E-40CA-80EE-418F90F501C2";
	setAttr ".i2" 1;
createNode multDL -n "MaterialStairBloomIrregularPatchRadius1";
	rename -uid "85EA4FEE-3748-EE16-68E0-D1AB445F49A6";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialStairBloomFeather";
	rename -uid "E1BF8F48-BF4A-3D13-A1BB-689F9B01F0C8";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialStairBloomFeather0";
	rename -uid "C5A36101-E54C-DFA9-2A4C-6D9903C5C462";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialStairBloomFeather1";
	rename -uid "7161B102-E843-41A9-76F4-F5B260A2A584";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialStairBloomFeather2";
	rename -uid "F86CE1F2-3B46-D280-4047-63ADA49F0685";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialStairBloomFeather3";
	rename -uid "165A24F2-2C4F-92DC-FC2F-B3B8F7F1E0EC";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialStairBloomFuzz";
	rename -uid "C1E4F9DF-F248-563D-380A-ECB8F3443390";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialStairBloomFuzzMatrix";
	rename -uid "984B41B3-F54D-D043-71C9-AA8C849E3F7C";
	setAttr ".re" -type "float2" 211 48 ;
	setAttr ".of" -type "float2" 0.99455261 0.64874268 ;
	setAttr ".r" 6.0000000000000009;
createNode noise -n "MaterialStairBloomColony";
	rename -uid "D109819D-8B4D-D9C4-BF88-5DB6D9DEA8CB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialStairBloomColonyMatrix";
	rename -uid "0BBD4212-6040-BAE9-3434-71A14B953C6D";
	setAttr ".re" -type "float2" 25 14 ;
	setAttr ".of" -type "float2" 0.7532959 0.30780029 ;
	setAttr ".r" 6.0000000000000009;
createNode noise -n "MaterialStairBloomSupportTooth";
	rename -uid "E9A98CCE-E646-45EA-F62F-D2905DCE5718";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialStairBloomSupportToothMatrix";
	rename -uid "6156845F-CC45-B94C-9D95-DCB4255F4EA3";
	setAttr ".re" -type "float2" 60 11 ;
	setAttr ".of" -type "float2" 0.96611023 0.33578491 ;
	setAttr ".r" 6.0000000000000009;
createNode plusMinusAverage -n "MaterialStairBloomCaught";
	rename -uid "4E12F0BD-1B46-EBAB-9BBC-88835661ED56";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialStairBloomCaught0";
	rename -uid "E171C3E3-C343-2B9E-78B1-A8AE940FFDB7";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialStairBloomCaught1";
	rename -uid "8F9A79A7-CF46-E330-F579-4B91DEA75761";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialStairBloomCaught2";
	rename -uid "7D1F7141-B94E-7EE3-1745-0B9C69F08819";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialStairBloomIsland";
	rename -uid "2681A41F-924E-5C4B-263E-0FBF551C99DE";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialStairBloomIsland0";
	rename -uid "32160005-E94C-E7B2-1097-C682DE64C5E6";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialStairBloomIsland1";
	rename -uid "3F9007C4-F146-D83B-2A79-C7A822B03259";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialStairBloomIsland2";
	rename -uid "AF0955F4-2F4A-C74B-414E-8D9A2E6F1C3A";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialStairBloomFilament";
	rename -uid "0B9E888B-F64C-9779-66B0-268DA3C2747E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialStairBloomFilamentMatrix";
	rename -uid "B3C1642F-E341-DE12-C7E9-C1B6358587A4";
	setAttr ".re" -type "float2" 269 94 ;
	setAttr ".of" -type "float2" 0.32173157 0.67485046 ;
	setAttr ".r" 27;
createNode plusMinusAverage -n "MaterialStairBloomTuft";
	rename -uid "C50A1A9A-2746-36BF-BE65-C181253CCFE9";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialStairBloomTuft0";
	rename -uid "6B0C5216-C14E-DC11-2793-53803CCBCC69";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialStairBloomTuft1";
	rename -uid "2126CC0C-3141-1D4B-8786-F7B21A75A1AC";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialStairBloomTuft2";
	rename -uid "F63B037E-6147-F5C3-76F6-7FA69B6F0531";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialStairBloomBunches";
	rename -uid "084B2BD2-8047-0133-FA6E-2D9C597F8AF1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialStairBloomBunches0";
	rename -uid "21155CE2-9540-0C40-0472-B2B2DB560F5D";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialStairBloomBunches1";
	rename -uid "5AFDEEBB-CF40-8354-A9DC-55B0AF2C6F7F";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialStairBloomBunches2";
	rename -uid "8DBEF5CC-CE44-42BB-DAD0-6B8FFF04D4AE";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialStairBloomSpots";
	rename -uid "4D0B505E-BF43-943D-C6BD-8BBD7A00A304";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialStairBloomSpots0";
	rename -uid "0D106CB8-AF4A-69D2-5850-508DA91E98D8";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialStairBloomSpots1";
	rename -uid "D600330F-DB4D-0692-33A7-5090C0AE6694";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialStairBloomSpots2";
	rename -uid "A001E67A-8646-AF11-1F63-CD8C6A961A85";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialStairBloomVariegation";
	rename -uid "6275E8F2-FF4C-4921-FEC5-C18FCD3D2803";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialStairBloomVariegation0";
	rename -uid "F8549624-0A44-DF2B-C404-749F3F0BF89D";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialStairBloomVariegation1";
	rename -uid "C5D04B93-8E4B-CEDD-F52D-0FA8328F84F3";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialStairBloomVariegation2";
	rename -uid "643267C4-9F44-BB8B-E4B1-14BA8D53EDB1";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialStairBloomVariegation3";
	rename -uid "04C4DA20-E244-5FD7-C2AD-81BBCEC636F4";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialStairBloomAdhering";
	rename -uid "110687C6-0243-3014-E7B1-B5A437D0DA1B";
createNode clamp -n "MaterialStairBloomOccupiedLimit";
	rename -uid "C7574309-634E-BB6B-261D-258071D39A5E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialStairBloomOccupied";
	rename -uid "ED656196-174E-470B-6332-FDAF7068583B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.29499998688697815;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.41299998760223389;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialStairBloomColourInputLimit";
	rename -uid "81605ADA-AD44-A734-7831-489A08BDFA9F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialStairBloomReliefInputLimit";
	rename -uid "4E70D96B-EF48-E47A-DF9C-31A8787E4FE6";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialStairBloomFinishInputLimit";
	rename -uid "2F0612AA-2E41-1E43-2B58-2C8138A80EC2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialStairBloomBody";
	rename -uid "DC2F1FFB-E047-0332-DB4D-D2A13CC98626";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.033104766 0.033104766 0.025186859 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.11697067 0.12743768 0.093058966 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.23455058 0.24228112 0.19120169 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.45078579 0.47932017 0.38642943 ;
createNode ramp -n "MaterialStairBloomFinish";
	rename -uid "816E133E-8043-20AC-C975-DF8CBB7F9EA0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.949 0.949 0.949 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.74949998 0.74949998 0.74949998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialStairBloomFieldSection";
	rename -uid "F8B1A024-4C4C-E853-4C52-40AEE5861ABC";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialStairBloom";
	rename -uid "AC464257-1F4A-DAEC-E98C-79A496FE27D9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.10600000000000001 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 37.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 5.83 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.247 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437999963760376;
	setAttr ".specular_anisotropy" 0.27300000190734863;
	setAttr ".subsurface" 0.12600000202655792;
	setAttr ".subsurface_scale" 0.0316;
	setAttr ".coat" 0.010999999940395355;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [14.6, 11.9, 0.10600000000000001], \"componentUuid\": \"ac268e1a-b266-5ecb-ab75-0365a89615ed\", \"composition\": \"Grey mould and filament clusters\", \"coverageMode\": \"cutout\", \"depthCm\": 0.10600000000000001, \"digest\": \"efe91fd2c9241539fc3c9f769e858d4e18ddb4d0e13036ad3af0444b633ae817\", \"domain\": \"surfaceHeight\", \"evidence\": \"Mottled pale raised patch with tufts following the support. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.247, \"finish\": \"Dull blue-grey tips and a dark underlayer\", \"heightCm\": 11.9, \"high\": 0.949, \"ior\": 1.438, \"key\": \"StairBloom\", \"largeMm\": 37.2, \"layerUuid\": \"40562995-35bb-5062-89bd-0a8605c6e6d0\", \"liquid\": false, \"low\": 0.55, \"midMm\": 5.83, \"name\": \"Wool runner, thin grey pile\", \"objectUuid\": \"192ad56c-e675-57f8-802e-b2803d85f904\", \"offset\": 0.19, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Along the dark wall beside a worn stair runner\", \"placementRules\": {\"opposite\": null, \"phase\": \"soft\", \"pores\": \"unresolved\", \"position\": [0.19, 0.56, 0.279, 0.55], \"profile\": {\"angle\": 6, \"aspect\": 1.51, \"count\": 6, \"fibre\": 4.4, \"fray\": 0.059, \"threshold\": 0.354, \"warp\": 0.205}, \"seat\": \"6fc6066d-23b8-5891-9fba-055c9692d300\", \"side\": 1, \"support\": {\"asset\": \"WoolStairRunner\", \"book\": \"Furnishing\", \"digest\": \"dad0d7d63f903dbba6a1e4f870c9fc081f29610cafbe64f2e26759cff4961944\", \"kind\": \"support\", \"uuid\": \"75314b8d-cae5-5f96-9e23-c6dd8f19bff9\"}}, \"process\": \"study_fungus_tuft\", \"runs\": 6, \"settings\": {\"anisotropy\": 0.273, \"coat\": 0.011, \"subsurface\": 0.126, \"subsurfaceMm\": 0.316}, \"sources\": [\"https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/textiles-costumes.html\"], \"structure\": \"Raised fine fibres in a patchy nap\", \"tones\": [\"33332c\", \"606456\", \"858779\", \"b3b8a7\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"5417e3c1-760e-5126-a788-b5c840c0001d\", \"warpFraction\": 0.205, \"widthCm\": 14.6}");
createNode bump2d -n "MaterialStairBloomImpression";
	rename -uid "34F79FB6-6D40-157F-D93E-C3A447110055";
	setAttr ".bd" 0.10599999874830246;
createNode shadingEngine -n "MaterialStairBloomCasting";
	rename -uid "B773B133-3C43-C3F9-9B29-97ADDCA22D3E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "C558904E-B040-96DF-5855-429B3BD88742";
createNode polyCube -n "polyCube7";
	rename -uid "0E9D437D-A146-A53B-DB87-DDBF5CEACD01";
	setAttr ".w" 14.6;
	setAttr ".h" 2.618;
	setAttr ".d" 11.9;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel7";
	rename -uid "F268C7AF-5543-136D-3B63-69A614FB7E98";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialStairBloomRead";
	rename -uid "4CB2D4C6-8F4F-53D6-A5DF-EFBDBB89B348";
createNode ramp -n "MaterialHollandFleckBreadth";
	rename -uid "D954076C-3043-4D7B-9703-8C89EBF625F1";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialHollandFleckBreadthFrame";
	rename -uid "6E67818E-694A-104B-AD6A-8D8C78F0F72F";
createNode ramp -n "MaterialHollandFleckLength";
	rename -uid "608CC157-1E43-6B71-AF68-63A8E79F0CEA";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialHollandFleckLengthFrame";
	rename -uid "FA21546F-C945-8DAF-BCEB-DDA7DF4DCF72";
createNode noise -n "MaterialHollandFleckColourCloud";
	rename -uid "F814DB1D-C44E-B157-7243-F88460A693EB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHollandFleckColourCloudMatrix";
	rename -uid "32D4B933-104A-8D0D-DE41-55923A5AD9BD";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.44517517 0.61668396 ;
createNode noise -n "MaterialHollandFleckVelour";
	rename -uid "FECB19AC-0044-DEF9-7712-A19728FD921D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHollandFleckVelourMatrix";
	rename -uid "C846841F-E34F-55C2-5F8E-DCBC30AB0A29";
	setAttr ".re" -type "float2" 36 17 ;
	setAttr ".of" -type "float2" 0.29144287 0.98660278 ;
createNode noise -n "MaterialHollandFleckFinalTooth";
	rename -uid "AA3CE38B-724A-35AA-84B5-D6BF421C93D0";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHollandFleckFinalToothMatrix";
	rename -uid "53820F00-D24F-058E-4A70-A8B33D0834D3";
	setAttr ".re" -type "float2" 309 184 ;
	setAttr ".of" -type "float2" 0.39944458 0.80296326 ;
createNode plusMinusAverage -n "MaterialHollandFleckFold";
	rename -uid "15CC4B7E-5048-344C-7424-9C99A1E0B8D2";
	setAttr -s 4 ".i1[3]"  -0.090719998;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHollandFleckFold0";
	rename -uid "204C5661-7A4E-0A29-4DB4-40BC4E066D3D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialHollandFleckFold1";
	rename -uid "71B3048A-B04C-D2A6-90C0-A4874EA0157C";
	setAttr ".i2" 0.14931;
createNode multDL -n "MaterialHollandFleckFold2";
	rename -uid "2C3ADC41-184E-381F-104A-08A08187B0A7";
	setAttr ".i2" 0.032130000000000006;
createNode plusMinusAverage -n "MaterialHollandFleckIrregularPatchX";
	rename -uid "4CC5A9DC-0647-FCA4-AA0B-088DE390CA80";
	setAttr -s 3 ".i1[2]"  -0.96577948;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHollandFleckIrregularPatchX0";
	rename -uid "D1A74B70-254B-FFD7-2E6A-FEBA55426AD3";
	setAttr ".i2" 1.9011406844106462;
createNode multDL -n "MaterialHollandFleckIrregularPatchX1";
	rename -uid "1771B228-864C-9B46-C79B-83B8EDCB2F12";
createNode plusMinusAverage -n "MaterialHollandFleckIrregularPatchY";
	rename -uid "073FDC29-7645-877E-2771-ADAD6B9F4367";
	setAttr -s 3 ".i1[2]"  -2.38007379;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHollandFleckIrregularPatchY0";
	rename -uid "FBA2290A-6348-04C6-387D-F78497240FBD";
createNode multDL -n "MaterialHollandFleckIrregularPatchY1";
	rename -uid "CEF1991B-D34F-7CD2-511E-EE967DAA9012";
	setAttr ".i2" 3.6900369003690034;
createNode multDL -n "MaterialHollandFleckIrregularPatchUU";
	rename -uid "71525E48-384F-94ED-160D-50BF32B2E867";
createNode multDL -n "MaterialHollandFleckIrregularPatchVV";
	rename -uid "96A278B4-7141-43D5-A7BE-F8ABD7105A7A";
createNode plusMinusAverage -n "MaterialHollandFleckIrregularPatchRadius";
	rename -uid "566BB823-B748-BE88-6233-D080BC0F7232";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHollandFleckIrregularPatchRadius0";
	rename -uid "243B4ADE-E043-409F-5389-D49CEF516875";
	setAttr ".i2" 1;
createNode multDL -n "MaterialHollandFleckIrregularPatchRadius1";
	rename -uid "08411CD9-2849-A157-1AE8-FE9D6D615B10";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialHollandFleckFeather";
	rename -uid "1EDF2329-2C46-2660-BAB0-A284261CAD18";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialHollandFleckFeather0";
	rename -uid "646776DE-4542-4C0E-01FF-1EB328EAC63C";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialHollandFleckFeather1";
	rename -uid "BEA183EC-3248-FAC6-F972-4B9C9D3EB7D2";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialHollandFleckFeather2";
	rename -uid "6CA5A6FB-0040-C059-FC71-249E28F3E9A5";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialHollandFleckFeather3";
	rename -uid "C9F61F72-5246-C078-E79F-DDBB31E2DAB2";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialHollandFleckFuzz";
	rename -uid "B766354B-4942-48EC-2E8D-3F95C8EE0276";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHollandFleckFuzzMatrix";
	rename -uid "A469894D-874A-EEA6-419B-159B2405C296";
	setAttr ".re" -type "float2" 662 123 ;
	setAttr ".of" -type "float2" 0.48612976 0.18022156 ;
createNode noise -n "MaterialHollandFleckColony";
	rename -uid "B1E2659C-B047-32F1-066F-F8A0D869EB57";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHollandFleckColonyMatrix";
	rename -uid "CB580F2D-6141-ED65-BF9D-808BEFC1F42C";
	setAttr ".re" -type "float2" 36 13 ;
	setAttr ".of" -type "float2" 0.82432556 0.85884094 ;
createNode noise -n "MaterialHollandFleckSupportTooth";
	rename -uid "9489466E-4B4B-3E3A-5410-D6A059487583";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHollandFleckSupportToothMatrix";
	rename -uid "A114F360-9647-05FD-4CDC-B7970AEDF644";
	setAttr ".re" -type "float2" 17 1 ;
	setAttr ".of" -type "float2" 0.99258423 0.51029968 ;
createNode plusMinusAverage -n "MaterialHollandFleckCaught";
	rename -uid "2FC06371-C04B-CBF6-2513-05A1483CBA4D";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHollandFleckCaught0";
	rename -uid "6A1E0E6D-3742-27B4-C24C-66A6E708642D";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialHollandFleckCaught1";
	rename -uid "0E988569-004B-87E8-8B25-CCAF6F5E17E8";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialHollandFleckCaught2";
	rename -uid "9EE5F167-E345-F619-6D0E-C4B9C35CF8EA";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialHollandFleckIsland";
	rename -uid "E1C8029C-E242-47F9-5E05-408F65D241C1";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHollandFleckIsland0";
	rename -uid "ED1948B7-8744-2E09-D2FD-22BA0857F70D";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialHollandFleckIsland1";
	rename -uid "39B20232-F24C-5E22-9477-53A8D09BB36A";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialHollandFleckIsland2";
	rename -uid "8A4B8074-2649-3660-5AB5-868A20009E42";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialHollandFleckFilament";
	rename -uid "60996EB4-6046-EF3D-FE8F-55B2DD6063D2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHollandFleckFilamentMatrix";
	rename -uid "0179222F-804C-5A0C-93C6-74BA48645757";
	setAttr ".re" -type "float2" 421 47 ;
	setAttr ".of" -type "float2" 0.37210083 0.18305969 ;
	setAttr ".r" 21;
createNode plusMinusAverage -n "MaterialHollandFleckTuft";
	rename -uid "D47885F0-CA45-B437-CF1A-C08EDEB9C8CB";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHollandFleckTuft0";
	rename -uid "8C0193C0-E748-ACB9-31E7-4E8BC215A448";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialHollandFleckTuft1";
	rename -uid "A2B997D8-6B4D-0907-9A82-4CBD79B6DD74";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialHollandFleckTuft2";
	rename -uid "F7E25276-9F48-419B-FEC6-129B3288187F";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialHollandFleckBunches";
	rename -uid "FFE7F480-0F49-6A04-F50D-0A957FC33C68";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHollandFleckBunches0";
	rename -uid "CB6B0C04-1A4C-D636-22DA-62858F65FC41";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialHollandFleckBunches1";
	rename -uid "8AB229A3-D94E-ADC9-7C81-1C983D5E6BF0";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialHollandFleckBunches2";
	rename -uid "CB1A14D9-3B47-D9BE-80C6-43831345573F";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialHollandFleckSpots";
	rename -uid "700DE3F7-344D-4D98-DC04-0B8DF81090EC";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHollandFleckSpots0";
	rename -uid "6B629CAE-524E-9E28-6BF9-2F90E96E63D2";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialHollandFleckSpots1";
	rename -uid "0D2C205B-A14A-DDBD-28D2-57B205A368B6";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialHollandFleckSpots2";
	rename -uid "D236A3CF-A945-96BE-0231-D7AA818D74E3";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialHollandFleckVariegation";
	rename -uid "1201ED80-B940-8071-BA8A-38AE9F6B2DA2";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialHollandFleckVariegation0";
	rename -uid "6D03E17B-EF49-4B91-9D72-5DAF55BC9F5B";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialHollandFleckVariegation1";
	rename -uid "38FC6BEE-6E43-A0D2-88CD-3EB88C551B60";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialHollandFleckVariegation2";
	rename -uid "9CA37169-5D48-7474-25F5-AD8CE41507EC";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialHollandFleckVariegation3";
	rename -uid "D137BE6F-F54B-C558-D469-BD970932C595";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialHollandFleckAdhering";
	rename -uid "440246C8-BF4F-E71F-18BC-AAB96D9B7C30";
createNode clamp -n "MaterialHollandFleckOccupiedLimit";
	rename -uid "A7D20A30-404B-E598-A94F-ECA570DF9FBC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialHollandFleckOccupied";
	rename -uid "926FB41E-FE4C-F232-D475-11ACD5365698";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.46799999475479126;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.59200000762939453;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialHollandFleckColourInputLimit";
	rename -uid "2A55CD42-CC4C-D621-C8AE-0A80222FF7D5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialHollandFleckReliefInputLimit";
	rename -uid "7952C53E-C14A-1B52-CEC7-B49F3F3AA802";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialHollandFleckFinishInputLimit";
	rename -uid "2AE9774C-6A46-4922-2A84-FBB059EF8F52";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialHollandFleckBody";
	rename -uid "09B633D7-324C-0739-E536-33A9B6A62B0B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.0051815165 0.0047769533 0.0043914421 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.017641954 0.015208514 0.012286488 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.056128491 0.048171826 0.031896032 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.12213878 0.10946171 0.070360094 ;
createNode ramp -n "MaterialHollandFleckFinish";
	rename -uid "78CC748A-2043-5496-4124-4AAB34CC24FB";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.64499998 0.64499998 0.64499998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
createNode ramp -n "MaterialHollandFleckFieldSection";
	rename -uid "BFAD29AB-F340-2D0C-CFE0-6C994FE9D687";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialHollandFleck";
	rename -uid "E629C8B0-F946-6178-B676-69BB0485F060";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 7.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.017599999999999998 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 29.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.123 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4630000591278076;
	setAttr ".specular_anisotropy" 0.045000001788139343;
	setAttr ".subsurface" 0.039999999105930328;
	setAttr ".subsurface_scale" 0.015;
	setAttr ".coat" 0.016000000759959221;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [11.4, 7.6, 0.017599999999999998], \"componentUuid\": \"05f5b7c2-ec0b-501f-b5f1-f5219c86f330\", \"composition\": \"Sparse mould spots on linen\", \"coverageMode\": \"cutout\", \"depthCm\": 0.017599999999999998, \"digest\": \"1643f1d83a7f34d52a1e73bfc1c2c383e2f125c30d776f394f70322add78c50a\", \"domain\": \"surfaceHeight\", \"evidence\": \"Dark colonies in separated small spots. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.123, \"finish\": \"Black centre and fading grey halo\", \"heightCm\": 7.6, \"high\": 0.89, \"ior\": 1.463, \"key\": \"HollandFleck\", \"largeMm\": 29.4, \"layerUuid\": \"ed48c0f0-c2bb-5f74-9ad2-64ade705a943\", \"liquid\": false, \"low\": 0.4, \"midMm\": 3.2, \"name\": \"Blind hem, black scattered spots\", \"objectUuid\": \"e8d04ca2-414e-5337-8675-0a3e55691e26\", \"offset\": 0.508, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Beside a draughty sash on the folded hem\", \"placementRules\": {\"opposite\": null, \"phase\": \"dry\", \"pores\": \"unresolved\", \"position\": [0.508, 0.645, 0.526, 0.271], \"profile\": {\"angle\": 0, \"aspect\": 1.82, \"count\": 7, \"fibre\": 11.16, \"fray\": 0.062, \"threshold\": 0.53, \"warp\": 0.189}, \"seat\": \"509f84a9-14af-5a9d-9e5e-866d5c82334f\", \"side\": 1, \"support\": {\"asset\": \"LinenHollandBlind\", \"book\": \"Linen\", \"digest\": \"28c6cbd7e3684e29f7efa87b142e28cdf0dedc6cee69e29a10434f32beb7d7ec\", \"kind\": \"support\", \"uuid\": \"e41d92c1-908b-5cdc-9aa9-0ada33ee0b42\"}}, \"process\": \"study_fungus_fleck\", \"runs\": 7, \"settings\": {\"anisotropy\": 0.045, \"coat\": 0.016, \"subsurface\": 0.04, \"subsurfaceMm\": 0.15}, \"sources\": [\"https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/textiles-costumes.html\"], \"structure\": \"Dark specks over fibres near the hem\", \"tones\": [\"100f0e\", \"24211d\", \"433e32\", \"625d4b\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"1b1d44e6-e79b-5dbc-aaf3-d2c27f509f68\", \"warpFraction\": 0.189, \"widthCm\": 11.4}");
createNode bump2d -n "MaterialHollandFleckImpression";
	rename -uid "85FF86C7-3A4F-EA5B-94C5-5FA704DABCAE";
	setAttr ".bd" 0.017599999904632568;
createNode shadingEngine -n "MaterialHollandFleckCasting";
	rename -uid "66939C4E-574E-974C-16B0-2C9FE8F6DD42";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "12D78FC5-DA46-FBBB-9379-84BE48DB824B";
createNode polyCube -n "polyCube8";
	rename -uid "487B5A91-0942-B6DB-D056-5EA5CDDAD83E";
	setAttr ".w" 11.4;
	setAttr ".h" 1.672;
	setAttr ".d" 7.6;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel8";
	rename -uid "4E627D7F-F04D-8F23-1ACD-F998F5A8F4D1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialHollandFleckRead";
	rename -uid "280020BD-8F41-8D97-D685-0F8186605292";
createNode ramp -n "MaterialSackTuftBreadth";
	rename -uid "D40D7985-B149-6CE1-F5AE-9FBC04AACDCD";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSackTuftBreadthFrame";
	rename -uid "FD6D4B73-FF49-2EBB-7534-27B24875BB5B";
createNode ramp -n "MaterialSackTuftLength";
	rename -uid "191128B2-C543-8E89-B9A1-D59CDAF1FEC8";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSackTuftLengthFrame";
	rename -uid "709B286F-4A4D-8B48-0156-0B81252AC864";
createNode noise -n "MaterialSackTuftColourCloud";
	rename -uid "5901F6CF-6D44-D77A-6BE9-4B9693C19050";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSackTuftColourCloudMatrix";
	rename -uid "99580149-6949-87F7-D623-34BFA020D867";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.90390015 0.0096435547 ;
createNode noise -n "MaterialSackTuftVelour";
	rename -uid "80BE0047-9C42-0D8A-BE9D-639386C8D0C3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSackTuftVelourMatrix";
	rename -uid "2CD2C00D-3C49-73F7-127F-C8B90B013794";
	setAttr ".re" -type "float2" 7 10 ;
	setAttr ".of" -type "float2" 0.15174866 0.01210022 ;
createNode noise -n "MaterialSackTuftFinalTooth";
	rename -uid "9C3ECCD3-B240-556D-9100-58B11837CD23";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSackTuftFinalToothMatrix";
	rename -uid "F26F2893-0248-4B43-1DCB-39B140713BF8";
	setAttr ".re" -type "float2" 282 503 ;
	setAttr ".of" -type "float2" 0.32037354 0.83589172 ;
createNode plusMinusAverage -n "MaterialSackTuftFold";
	rename -uid "D905782F-494E-B9FB-8BCA-F998C4C80918";
	setAttr -s 4 ".i1[3]"  -0.1032;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSackTuftFold0";
	rename -uid "4D6E52CC-5B48-8E6D-02A5-CB821C668CE9";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSackTuftFold1";
	rename -uid "518AC825-8840-C0A0-A17E-3D9C0898042E";
	setAttr ".i2" 0.16985;
createNode multDL -n "MaterialSackTuftFold2";
	rename -uid "5976D1B0-A444-29B8-D71C-85801FB2D02A";
	setAttr ".i2" 0.03655;
createNode plusMinusAverage -n "MaterialSackTuftIrregularPatchX";
	rename -uid "59866F0F-BF45-4159-692C-C7B4DF55DEBA";
	setAttr -s 3 ".i1[2]"  -2.40184069;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSackTuftIrregularPatchX0";
	rename -uid "3AD78219-5845-9D72-E3D7-DA9BEB74C433";
	setAttr ".i2" 4.5426855773595261;
createNode multDL -n "MaterialSackTuftIrregularPatchX1";
	rename -uid "0C3071B7-B046-F2C9-308E-299E21014A08";
	setAttr ".i2" 0.15863407592045894;
createNode plusMinusAverage -n "MaterialSackTuftIrregularPatchY";
	rename -uid "2DEAE024-DA4F-C4CC-3E81-2DA2FE9B8A4F";
	setAttr -s 3 ".i1[2]"  -0.75547487;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSackTuftIrregularPatchY0";
	rename -uid "78753799-D049-7720-47EC-FD9C4475C5FB";
	setAttr ".i2" -0.057212289676231098;
createNode multDL -n "MaterialSackTuftIrregularPatchY1";
	rename -uid "AB29EC12-A848-20E2-5CD2-F795062F02DB";
	setAttr ".i2" 1.6383456180640914;
createNode multDL -n "MaterialSackTuftIrregularPatchUU";
	rename -uid "1E55BEFA-0144-BBD0-142B-A88217B6D627";
createNode multDL -n "MaterialSackTuftIrregularPatchVV";
	rename -uid "AFD692CA-2E4B-E56D-5616-458A51BF13CF";
createNode plusMinusAverage -n "MaterialSackTuftIrregularPatchRadius";
	rename -uid "D510243C-1541-E760-684F-5081BA8431F6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSackTuftIrregularPatchRadius0";
	rename -uid "C9630A13-F043-F3E2-3A9A-DCA9AA9539C3";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSackTuftIrregularPatchRadius1";
	rename -uid "11754AF1-8C4C-DE02-DC4D-B8BBE1941580";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSackTuftFeather";
	rename -uid "51CE9CDD-DE47-6EE9-05A4-D69150626802";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSackTuftFeather0";
	rename -uid "4D763D15-B240-BD4D-7C3C-098C7BF6BC89";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialSackTuftFeather1";
	rename -uid "E0DA7D51-334E-5056-66DC-9EB2F99F0D6C";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialSackTuftFeather2";
	rename -uid "AF6F90B6-3647-9C5D-506D-C89BF2F40B86";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialSackTuftFeather3";
	rename -uid "558A32F6-724A-8EB5-28C4-84BE2183C39C";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialSackTuftFuzz";
	rename -uid "33F717A3-9B4D-8703-5B98-86AC0BCCA43A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSackTuftFuzzMatrix";
	rename -uid "D8E34BDD-EB42-1D92-2D53-D38566DA3D93";
	setAttr ".re" -type "float2" 403 224 ;
	setAttr ".of" -type "float2" 0.48193359 0.58726501 ;
	setAttr ".r" 2;
createNode noise -n "MaterialSackTuftColony";
	rename -uid "6FDF007E-F545-C705-DDB1-DAB4C7901601";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSackTuftColonyMatrix";
	rename -uid "3EECFF24-7041-A8F9-0DE8-18AAC2786117";
	setAttr ".re" -type "float2" 7 6 ;
	setAttr ".of" -type "float2" 0.74710083 0.14193726 ;
	setAttr ".r" 2;
createNode noise -n "MaterialSackTuftSupportTooth";
	rename -uid "4881D79E-EE4C-1AED-BAC2-3BB1B751A063";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSackTuftSupportToothMatrix";
	rename -uid "38EBF570-CD44-6A7D-CC2F-039FFF8F8520";
	setAttr ".re" -type "float2" 33 7 ;
	setAttr ".of" -type "float2" 0.97799683 0.020324707 ;
	setAttr ".r" 2;
createNode plusMinusAverage -n "MaterialSackTuftCaught";
	rename -uid "6739811C-E142-FD2C-3BE9-D39C0C0387FF";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSackTuftCaught0";
	rename -uid "4183397A-164F-7AEC-F3E7-5FB8815254B0";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialSackTuftCaught1";
	rename -uid "4A9C632D-FE44-BAD7-C3BA-ADB4B56192CD";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialSackTuftCaught2";
	rename -uid "69C98EA6-4D40-851C-C2DB-AB9355754633";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialSackTuftIsland";
	rename -uid "F3D6C360-2A43-EA62-EB47-1FB052CC3045";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSackTuftIsland0";
	rename -uid "F0D64DED-994C-A540-BC2D-778017E4F9B5";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialSackTuftIsland1";
	rename -uid "597C72F2-8F45-5420-49A1-EBB982D35F6D";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSackTuftIsland2";
	rename -uid "4F92985E-BC4D-17B6-7204-69970704787F";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialSackTuftFilament";
	rename -uid "518FBD2A-FE4E-A26F-D49F-5980967D1506";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSackTuftFilamentMatrix";
	rename -uid "58CD5FC8-6E44-CB71-7110-83A087A321B3";
	setAttr ".re" -type "float2" 256 103 ;
	setAttr ".of" -type "float2" 0.2147522 0.90562439 ;
	setAttr ".r" 23;
createNode plusMinusAverage -n "MaterialSackTuftTuft";
	rename -uid "18546533-8342-9AC2-1B8E-CB9FDD7937E7";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSackTuftTuft0";
	rename -uid "92328D51-7546-B24E-AFB8-8CB311A45A22";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialSackTuftTuft1";
	rename -uid "B3D922B8-5942-A42C-E10D-0F81E53FCB11";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialSackTuftTuft2";
	rename -uid "93A817FF-6F47-7F00-0CCA-63849140819E";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialSackTuftBunches";
	rename -uid "EA580485-6445-9A43-DD27-CEB13E5179F4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSackTuftBunches0";
	rename -uid "3B167522-EE46-B024-671F-AF9259213D81";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialSackTuftBunches1";
	rename -uid "2F729914-F348-4F8F-DF74-63BE176F7C6B";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialSackTuftBunches2";
	rename -uid "2492AC32-5F4E-B4AF-1822-82ACD8A2D617";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialSackTuftSpots";
	rename -uid "BB9D8979-0A42-8105-DB72-EE9CDF5C501B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSackTuftSpots0";
	rename -uid "B9E55137-3049-FE9E-592E-7E86962B084F";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSackTuftSpots1";
	rename -uid "F2D0F1D9-1F40-A202-5823-2EBEB15E4916";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialSackTuftSpots2";
	rename -uid "6A6D244B-954E-F130-B1EB-FFB1F067A859";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialSackTuftVariegation";
	rename -uid "A7A671CB-054A-6607-4DF1-FF9DD032C076";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSackTuftVariegation0";
	rename -uid "9251473B-9540-5A14-4066-449ECBED04F2";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialSackTuftVariegation1";
	rename -uid "016DB1AB-B945-6100-11BA-6391363F7F31";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialSackTuftVariegation2";
	rename -uid "FE836ACE-9040-3C26-2490-5A8C0EE53B35";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialSackTuftVariegation3";
	rename -uid "1B04EA3E-B549-ABA3-AB12-F8B6DE29C04F";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialSackTuftAdhering";
	rename -uid "3DCE2150-9947-E15C-1A05-BCBB5DA916E6";
createNode clamp -n "MaterialSackTuftOccupiedLimit";
	rename -uid "9891D0FE-5546-00B9-5460-6CA065430174";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSackTuftOccupied";
	rename -uid "57CCFB22-1D4A-1C09-B032-92AABB35D512";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.40799999237060547;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialSackTuftColourInputLimit";
	rename -uid "F58C32FA-A544-6A09-D11D-E38CC55E1A19";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSackTuftReliefInputLimit";
	rename -uid "09E6C5C9-4946-5E67-6207-BB89CD9231E8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSackTuftFinishInputLimit";
	rename -uid "CD1054F2-3C4A-9712-90DB-6D8A25072107";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSackTuftBody";
	rename -uid "BA0ACAF0-3545-A51B-94F8-60AE38259EB5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.016807375 0.0085681258 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.088655584 0.072271854 0.01850022 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.16513219 0.13843161 0.039546236 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.41254261 0.3277781 0.10946171 ;
createNode ramp -n "MaterialSackTuftFinish";
	rename -uid "62E72ABB-7A44-3BBC-381F-0EBF4F6CC08B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.94599998 0.94599998 0.94599998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.76800001 0.76800001 0.76800001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
createNode ramp -n "MaterialSackTuftFieldSection";
	rename -uid "90BBC874-3A44-4305-7DCF-55807384DF87";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSackTuft";
	rename -uid "1A4C6C05-5D44-881F-1FDB-90B7465B91FA";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.3 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0857 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 42.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 6.77 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.165 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4570000171661377;
	setAttr ".specular_anisotropy" 0.061000000685453415;
	setAttr ".subsurface" 0.068999998271465302;
	setAttr ".subsurface_scale" 0.023200000000000002;
	setAttr ".coat" 0.0020000000949949026;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [9.3, 18.6, 0.0857], \"componentUuid\": \"ef67f4cc-4bc9-587d-9969-12450c29cae9\", \"composition\": \"Mould above the woven ridge\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0857, \"digest\": \"95bb82f6595bf731043f68012d44cafa2568df3f724f7fc0c2c3e51dd6173e3c\", \"domain\": \"surfaceHeight\", \"evidence\": \"Mottled pale raised patch with tufts following the support. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.165, \"finish\": \"Dust-green and olive-grey raised points\", \"heightCm\": 18.6, \"high\": 0.946, \"ior\": 1.457, \"key\": \"SackTuft\", \"largeMm\": 42.2, \"layerUuid\": \"973e410e-ffa6-504f-9247-4405ab73bad5\", \"liquid\": false, \"low\": 0.59, \"midMm\": 6.77, \"name\": \"Hemp seam, olive tufts\", \"objectUuid\": \"629ccfff-7c36-5fb7-8b97-1643315ae668\", \"offset\": 0.512, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Down a damp warehouse sack seam\", \"placementRules\": {\"opposite\": null, \"phase\": \"damp\", \"pores\": \"unresolved\", \"position\": [0.512, 0.479, 0.22, 0.61], \"profile\": {\"angle\": 2, \"aspect\": 2.2, \"count\": 9, \"fibre\": 9.41, \"fray\": 0.069, \"threshold\": 0.339, \"warp\": 0.215}, \"seat\": \"36d18706-20a3-5323-af1f-cac97cb3b16f\", \"side\": 1, \"support\": {\"asset\": \"HempSackcloth\", \"book\": \"Linen\", \"digest\": \"34c8b3d91daabbcf0b8645685d3a94e5324ef96e4e348ebddb1ad2fa61659251\", \"kind\": \"support\", \"uuid\": \"393490c2-d671-5379-ad4d-b9213c2eb3ec\"}}, \"process\": \"study_fungus_tuft\", \"runs\": 9, \"settings\": {\"anisotropy\": 0.061, \"coat\": 0.002, \"subsurface\": 0.069, \"subsurfaceMm\": 0.232}, \"sources\": [\"https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/textiles-costumes.html\"], \"structure\": \"Broken tufts catch high threads\", \"tones\": [\"242317\", \"544c25\", \"716838\", \"ac9b5d\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"d50d9669-0bc0-5f40-8b15-aac3823e82f3\", \"warpFraction\": 0.215, \"widthCm\": 9.3}");
createNode bump2d -n "MaterialSackTuftImpression";
	rename -uid "8F85F682-0043-D15C-93A3-DE98F39325C1";
	setAttr ".bd" 0.085699997842311859;
createNode shadingEngine -n "MaterialSackTuftCasting";
	rename -uid "8106C38C-524E-77AD-3B6C-F5A536EB6D90";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "DA9EAEC0-094E-4149-313F-5C92EEC6E25F";
createNode polyCube -n "polyCube9";
	rename -uid "DE700759-2641-243D-DF1C-27B00EEB5773";
	setAttr ".w" 9.3;
	setAttr ".h" 2.0460000000000003;
	setAttr ".d" 18.6;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel9";
	rename -uid "6DC9CF7C-E64D-8478-7442-2A9687AA5398";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSackTuftRead";
	rename -uid "2B0E15E1-D943-4A59-8521-6987BA049C9C";
createNode ramp -n "MaterialHarnessBloomBreadth";
	rename -uid "1D92750C-6E46-4C3A-AE85-5D8AA132F054";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialHarnessBloomBreadthFrame";
	rename -uid "E93FB609-0B41-7CA1-43FD-9AB1600E3167";
createNode ramp -n "MaterialHarnessBloomLength";
	rename -uid "FCCB52FB-B541-CAA5-98B4-FE902717BCEF";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialHarnessBloomLengthFrame";
	rename -uid "420289E7-A646-1F0E-1A27-94B18B65BADC";
createNode noise -n "MaterialHarnessBloomColourCloud";
	rename -uid "2285B9AC-1C44-8927-1E6F-77A9D635E6C6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHarnessBloomColourCloudMatrix";
	rename -uid "72403CE3-C242-04B1-4A80-258282B53F8A";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.58018494 0.45571899 ;
createNode noise -n "MaterialHarnessBloomVelour";
	rename -uid "491D00EB-7144-E8A4-39CA-12910FE9A4A9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessBloomVelourMatrix";
	rename -uid "9F5524DD-7F42-7B47-ADA4-9FB2F95B2D0A";
	setAttr ".re" -type "float2" 18 25 ;
	setAttr ".of" -type "float2" 0.3712616 0.31289673 ;
createNode noise -n "MaterialHarnessBloomFinalTooth";
	rename -uid "7696494B-744C-22A1-D496-13A7CD269C49";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessBloomFinalToothMatrix";
	rename -uid "FAADC401-624D-FD50-2598-6DAA27524E6F";
	setAttr ".re" -type "float2" 277 484 ;
	setAttr ".of" -type "float2" 0.13775635 0.85862732 ;
createNode plusMinusAverage -n "MaterialHarnessBloomFold";
	rename -uid "7D975265-CE4D-B50B-24D0-52B417C97757";
	setAttr -s 4 ".i1[3]"  -0.065760002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessBloomFold0";
	rename -uid "A8F95C82-CD49-2810-3353-BEB39D01C329";
	setAttr ".i2" 1;
createNode multDL -n "MaterialHarnessBloomFold1";
	rename -uid "3BC07257-0347-38B2-27AB-6CB4DDBF55F9";
	setAttr ".i2" 0.10823;
createNode multDL -n "MaterialHarnessBloomFold2";
	rename -uid "B41109F0-2149-EFE3-AEF1-F59D84C9BBE2";
	setAttr ".i2" 0.023290000000000005;
createNode plusMinusAverage -n "MaterialHarnessBloomIrregularPatchX";
	rename -uid "C51E42C9-214C-2F13-4EF9-99ABB58B7B0F";
	setAttr -s 3 ".i1[2]"  -1.79513633;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessBloomIrregularPatchX0";
	rename -uid "5E1E8BE2-EB43-D23B-3DA0-1C814A5B56B2";
	setAttr ".i2" 2.6898269692176746;
createNode multDL -n "MaterialHarnessBloomIrregularPatchX1";
	rename -uid "40F74E30-334F-A82C-2F9A-1C8F9A187459";
	setAttr ".i2" -0.33026922332018288;
createNode plusMinusAverage -n "MaterialHarnessBloomIrregularPatchY";
	rename -uid "16B60E09-E540-9807-4B03-1590945D8CC2";
	setAttr -s 3 ".i1[2]"  -1.14234769;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessBloomIrregularPatchY0";
	rename -uid "556C6828-964A-AF73-7241-75A2E9381C18";
	setAttr ".i2" 0.233914286766118;
createNode multDL -n "MaterialHarnessBloomIrregularPatchY1";
	rename -uid "64845D2D-5D4E-3E7A-F393-54B888B312AE";
	setAttr ".i2" 1.9050789858758579;
createNode multDL -n "MaterialHarnessBloomIrregularPatchUU";
	rename -uid "0EDC9C86-0641-6DE2-5F51-959E1BF000EB";
createNode multDL -n "MaterialHarnessBloomIrregularPatchVV";
	rename -uid "3FC4913C-EB40-11CC-D78F-979E2A416180";
createNode plusMinusAverage -n "MaterialHarnessBloomIrregularPatchRadius";
	rename -uid "323D9181-FC42-CF4B-860B-B2AF8ED08374";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessBloomIrregularPatchRadius0";
	rename -uid "4ADDA84B-9A4C-FCD5-7357-2999AAD29B6D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialHarnessBloomIrregularPatchRadius1";
	rename -uid "607FDA29-2A49-E9D9-F619-818CC0F786E5";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialHarnessBloomFeather";
	rename -uid "1046E80A-6D43-8CB8-BC81-1CBEB1035FA0";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialHarnessBloomFeather0";
	rename -uid "FAA053DE-D141-7D46-3CFC-F4A1E06A61E6";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialHarnessBloomFeather1";
	rename -uid "1ACD46E1-A04E-2A73-7D8A-D7A60D07663D";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialHarnessBloomFeather2";
	rename -uid "4590D363-5847-C434-4063-068581E1AC54";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialHarnessBloomFeather3";
	rename -uid "CB777594-574E-9C74-9213-78B48EC80561";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialHarnessBloomFuzz";
	rename -uid "417A3D68-5A41-9162-3F10-C5AD1A946F26";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessBloomFuzzMatrix";
	rename -uid "BF245374-3047-FBF2-5CBF-9C82C9AC2DB4";
	setAttr ".re" -type "float2" 396 215 ;
	setAttr ".of" -type "float2" 0.66836548 0.67256165 ;
	setAttr ".r" -7;
createNode noise -n "MaterialHarnessBloomColony";
	rename -uid "809E8FE4-7243-63DF-2197-4C8B4D183709";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessBloomColonyMatrix";
	rename -uid "D9516915-2745-6827-4B17-03A9E7E8FBC6";
	setAttr ".re" -type "float2" 18 29 ;
	setAttr ".of" -type "float2" 0.77563477 0.46614075 ;
	setAttr ".r" -7;
createNode noise -n "MaterialHarnessBloomSupportTooth";
	rename -uid "AE78766A-5344-189B-B3C1-5189BCF16593";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHarnessBloomSupportToothMatrix";
	rename -uid "BB45D9F2-4C45-8A02-119A-5F9B82D0A687";
	setAttr ".re" -type "float2" 7 4 ;
	setAttr ".of" -type "float2" 0.97953796 0.82151794 ;
	setAttr ".r" -7;
createNode plusMinusAverage -n "MaterialHarnessBloomCaught";
	rename -uid "A24FFAFF-F546-7368-8123-F7A5F2204415";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessBloomCaught0";
	rename -uid "59C961BF-4D47-E812-FE02-D5BA976AD49E";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialHarnessBloomCaught1";
	rename -uid "9F86CE95-6C4C-C3F9-63FE-B59E0DE6CE53";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialHarnessBloomCaught2";
	rename -uid "36B1A93F-214C-3482-6B0B-669A747929FC";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialHarnessBloomIsland";
	rename -uid "13E0F536-C44A-6B80-DD28-3DAEF38DF5E5";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessBloomIsland0";
	rename -uid "C8054464-554F-5A90-000F-81A2C2B41B2A";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialHarnessBloomIsland1";
	rename -uid "CA4501D1-CD48-1966-A798-0A975CC3AE50";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialHarnessBloomIsland2";
	rename -uid "319C5915-444D-ACB0-0CCD-E48E21627556";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialHarnessBloomFilament";
	rename -uid "4A81C31A-D141-3700-3C7A-8D881B271D16";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessBloomFilamentMatrix";
	rename -uid "042090A0-3B48-70DB-9EE6-6180C5CA54B7";
	setAttr ".re" -type "float2" 252 275 ;
	setAttr ".of" -type "float2" 0.046813965 0.48828125 ;
	setAttr ".r" 14;
createNode plusMinusAverage -n "MaterialHarnessBloomTuft";
	rename -uid "34EA93A3-D64C-E8B4-E451-B7BFFAE1DD87";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessBloomTuft0";
	rename -uid "31A2072F-1842-D36B-8876-85AB18894A0E";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialHarnessBloomTuft1";
	rename -uid "14884B0C-DB40-7F4F-0F42-DB800A2C0CA2";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialHarnessBloomTuft2";
	rename -uid "D16984CF-E044-84AC-20D9-20ABC23A2694";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialHarnessBloomBunches";
	rename -uid "B3ABB2B9-F64A-3293-E9FF-59BF521A3A21";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessBloomBunches0";
	rename -uid "B79FE3E6-DA4B-817D-26FB-44AC490AC99F";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialHarnessBloomBunches1";
	rename -uid "2295F079-3B46-8682-E42C-3A8597A232A9";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialHarnessBloomBunches2";
	rename -uid "984774F7-494C-C6DB-8035-28AF1C206C7E";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialHarnessBloomSpots";
	rename -uid "ACD2550F-A440-CBB0-0A12-F8A197899564";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessBloomSpots0";
	rename -uid "4F4C4DE7-154A-E31E-7CAA-C9BCA9C48D93";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialHarnessBloomSpots1";
	rename -uid "D37F06A3-7B4B-C1C6-8D69-099CA65508F5";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialHarnessBloomSpots2";
	rename -uid "F11AD8D8-754A-9C3A-F654-02A7366EAD5D";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialHarnessBloomVariegation";
	rename -uid "9801CFCB-CE47-F0F1-6689-9FA155795032";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialHarnessBloomVariegation0";
	rename -uid "BC7717E5-7A4E-972C-0EE3-FEAB96B59AB8";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialHarnessBloomVariegation1";
	rename -uid "9A9E685F-B048-0324-07C8-C78EADEA6DFF";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialHarnessBloomVariegation2";
	rename -uid "017B813A-4249-A1DE-A987-D3B5EC0A1795";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialHarnessBloomVariegation3";
	rename -uid "6792C902-EF43-3908-20D9-0D95B7EC1467";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialHarnessBloomAdhering";
	rename -uid "DBF0BBBD-9A47-DD06-FC14-72BBC57B9CDE";
createNode clamp -n "MaterialHarnessBloomOccupiedLimit";
	rename -uid "425476B1-AB41-756A-4487-D38F1D038885";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialHarnessBloomOccupied";
	rename -uid "5BE9A9A2-AE4B-7BA0-6C98-DA87CDA7EFCC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.24400000274181366;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.34599998593330383;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialHarnessBloomColourInputLimit";
	rename -uid "5A8AE6BA-0145-9213-2F39-539DF073107D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialHarnessBloomReliefInputLimit";
	rename -uid "59ACAD40-2446-3199-F496-3388D6472AE3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialHarnessBloomFinishInputLimit";
	rename -uid "78027542-774A-D601-B0C1-5EBA75298BB9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialHarnessBloomBody";
	rename -uid "8FC82247-9843-3646-DCC5-69A31DA38CE6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.043735031 0.040915199 0.036889449 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.13563333 0.14126329 0.13843161 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.28314874 0.30498731 0.30054379 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.51491767 0.53947949 0.51491767 ;
createNode ramp -n "MaterialHarnessBloomFinish";
	rename -uid "F47AD85A-1141-A981-52F4-F5A06C7D4DD8";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.94599998 0.94599998 0.94599998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.76800001 0.76800001 0.76800001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
createNode ramp -n "MaterialHarnessBloomFieldSection";
	rename -uid "5CD48F88-9F44-9B34-8F69-AFB4DD3FF694";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialHarnessBloom";
	rename -uid "2188A851-EC49-2AC8-76AE-7C8D47020B73";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.038400000000000004 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 22.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 4.09 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.13 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4570000171661377;
	setAttr ".specular_anisotropy" 0.061000000685453415;
	setAttr ".subsurface" 0.068999998271465302;
	setAttr ".subsurface_scale" 0.023200000000000002;
	setAttr ".coat" 0.0020000000949949026;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [7.2, 14.1, 0.038400000000000004], \"componentUuid\": \"74dbc476-18bc-5fa3-b4c2-96a5ae04eeb8\", \"composition\": \"Pale mould islands and fine hairs\", \"coverageMode\": \"cutout\", \"depthCm\": 0.038400000000000004, \"digest\": \"1c8583d606009359a5dcb30bc4f31bbd9c1569a75db08576b7887a3bc8bdd279\", \"domain\": \"surfaceHeight\", \"evidence\": \"A thin or diffuse powdery surface. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.13, \"finish\": \"Pale bluish white on protected surfaces\", \"heightCm\": 14.1, \"high\": 0.946, \"ior\": 1.457, \"key\": \"HarnessBloom\", \"largeMm\": 22.2, \"layerUuid\": \"0f10401e-c5fe-5323-89d9-0860c9b5d56b\", \"liquid\": false, \"low\": 0.59, \"midMm\": 4.09, \"name\": \"Powdery grey patches on belting\", \"objectUuid\": \"9b1b7f9b-7935-53ee-b2d2-e771c2219704\", \"offset\": 0.73, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Toward the cut edge facing a damp brick wall\", \"placementRules\": {\"opposite\": null, \"phase\": \"dark shelter\", \"pores\": \"unresolved\", \"position\": [0.73, 0.51, 0.369, 0.521], \"profile\": {\"angle\": -7, \"aspect\": 1.193, \"count\": 11, \"fibre\": 3.38, \"fray\": 0.051, \"threshold\": 0.295, \"warp\": 0.137}, \"seat\": \"11a83fe1-d7d9-5eac-bb2c-ca135be6ee0e\", \"side\": 1, \"support\": {\"asset\": \"LeatherBelting\", \"book\": \"Tannery\", \"digest\": \"3fbbbd036583735aa6b3516d54c134ac57ad4ed1e016c5e4dfb271afc0e1bb28\", \"kind\": \"support\", \"uuid\": \"b5cc471d-60de-508a-b39e-7afe2be3f30a\"}}, \"process\": \"study_fungus_powder\", \"runs\": 11, \"settings\": {\"anisotropy\": 0.061, \"coat\": 0.002, \"subsurface\": 0.069, \"subsurfaceMm\": 0.232}, \"sources\": [\"https://www.canada.ca/en/conservation-institute/services/conservation-preservation-publications/canadian-conservation-institute-notes/care-alum-vegetable-mineral-leather.html\", \"https://www.canada.ca/en/conservation-institute/services/conservation-preservation-publications/canadian-conservation-institute-notes/removing-mould-leather.html\"], \"structure\": \"Thin grey islands and dusty angular breaks\", \"tones\": [\"3b3936\", \"676968\", \"919695\", \"bec2be\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"fe8364fb-1ba0-5ff4-8a41-11d56d38c559\", \"warpFraction\": 0.137, \"widthCm\": 7.2}");
createNode bump2d -n "MaterialHarnessBloomImpression";
	rename -uid "F1687A82-3E47-8271-9A80-A88A610A07B9";
	setAttr ".bd" 0.03840000182390213;
createNode shadingEngine -n "MaterialHarnessBloomCasting";
	rename -uid "A4F74B04-1C40-6F8E-8BC4-B29A9697C6F6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "0476244E-614C-7EFB-15E2-9EBA7A292136";
createNode polyCube -n "polyCube10";
	rename -uid "E7FB063B-CF40-F940-27AA-53B4B5192FB6";
	setAttr ".w" 7.2;
	setAttr ".h" 1.584;
	setAttr ".d" 14.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel10";
	rename -uid "FD6C5671-214C-9B11-0E1F-3DB420B8B70A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialHarnessBloomRead";
	rename -uid "2BC6AE7B-A440-0C15-C568-F189BDEB7AB5";
createNode ramp -n "MaterialHarnessSpewBreadth";
	rename -uid "0617377D-404B-8C8F-AE1A-DC8E52BCF591";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialHarnessSpewBreadthFrame";
	rename -uid "429AC88B-844D-D5DE-343F-9FBCCAAD7F73";
createNode ramp -n "MaterialHarnessSpewLength";
	rename -uid "69C6A644-CD44-8542-3C6E-FBB53FF13DA8";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialHarnessSpewLengthFrame";
	rename -uid "6BA17CA3-784F-1827-0F5B-3794501AAC12";
createNode noise -n "MaterialHarnessSpewColourCloud";
	rename -uid "361AB73F-B241-FF7E-8999-3DA522603F6D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHarnessSpewColourCloudMatrix";
	rename -uid "1FAA5A11-F744-3851-79EE-4F977B6FDE2A";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.73724365 0.75512695 ;
createNode noise -n "MaterialHarnessSpewVelour";
	rename -uid "596CF85E-0C48-0E8E-B5F8-20A5600364B6";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 6;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessSpewVelourMatrix";
	rename -uid "628F7DB5-4341-3EB6-9E82-0ABC3EF2F470";
	setAttr ".re" -type "float2" 5 7 ;
	setAttr ".of" -type "float2" 0.47419739 0.55502319 ;
createNode noise -n "MaterialHarnessSpewFinalTooth";
	rename -uid "86D9A7F7-CA42-6BE6-32D5-7C8EDCA4C19E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessSpewFinalToothMatrix";
	rename -uid "B843EE49-A44C-25F8-611C-F59CF016161A";
	setAttr ".re" -type "float2" 468 817 ;
	setAttr ".of" -type "float2" 0.16395569 0.9420166 ;
createNode plusMinusAverage -n "MaterialHarnessSpewFold";
	rename -uid "9AAD1DA5-8C4B-7FBD-84BF-2DAB26B86794";
	setAttr -s 4 ".i1[3]"  -0.065760002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessSpewFold0";
	rename -uid "4A936AD1-2843-F7A8-FED5-E984090DF4FE";
	setAttr ".i2" 1;
createNode multDL -n "MaterialHarnessSpewFold1";
	rename -uid "398910BD-4C43-83F0-095D-87BDEE5216B0";
	setAttr ".i2" 0.10823;
createNode multDL -n "MaterialHarnessSpewFold2";
	rename -uid "85CE7949-BD42-FE91-D073-A7AD5795F746";
	setAttr ".i2" 0.023290000000000005;
createNode plusMinusAverage -n "MaterialHarnessSpewIrregularPatchX";
	rename -uid "D2C17D20-F647-9982-F218-DEAEFD494D9D";
	setAttr -s 3 ".i1[2]"  -1.79513633;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessSpewIrregularPatchX0";
	rename -uid "B3E63BEC-0F4A-70DA-839D-CEA0BA280FE7";
	setAttr ".i2" 2.6898269692176746;
createNode multDL -n "MaterialHarnessSpewIrregularPatchX1";
	rename -uid "5A6BE65C-3047-DB59-5B0B-29926D1A7BC6";
	setAttr ".i2" -0.33026922332018288;
createNode plusMinusAverage -n "MaterialHarnessSpewIrregularPatchY";
	rename -uid "53A354DC-994F-CE0F-0E72-F991A639DD28";
	setAttr -s 3 ".i1[2]"  -1.14234769;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessSpewIrregularPatchY0";
	rename -uid "030FE0C3-744A-99C4-869F-67B455C71483";
	setAttr ".i2" 0.233914286766118;
createNode multDL -n "MaterialHarnessSpewIrregularPatchY1";
	rename -uid "9BB81407-B84A-A42D-EC48-49B19AB30C73";
	setAttr ".i2" 1.9050789858758579;
createNode multDL -n "MaterialHarnessSpewIrregularPatchUU";
	rename -uid "AD67D69B-6447-E2A8-05D7-AEA413128DF1";
createNode multDL -n "MaterialHarnessSpewIrregularPatchVV";
	rename -uid "CE9E8EDE-9E4C-DB1E-5AE0-1A98EBEC4D4C";
createNode plusMinusAverage -n "MaterialHarnessSpewIrregularPatchRadius";
	rename -uid "D4314607-5341-C426-FA89-9CBDEFE22F1C";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessSpewIrregularPatchRadius0";
	rename -uid "3C9589C3-5D4D-BD92-C378-55AC0FFA346B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialHarnessSpewIrregularPatchRadius1";
	rename -uid "EFE62E06-2A4D-1687-0EB2-16AA667DA87F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialHarnessSpewFeather";
	rename -uid "1D1BEBF9-B942-D00B-4730-08948B833A59";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialHarnessSpewFeather0";
	rename -uid "5862059D-0249-EE6D-6EBD-B985DCD28D97";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialHarnessSpewFeather1";
	rename -uid "1A16F19F-CF41-D5AA-6A27-04A0AAF67EA4";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialHarnessSpewFeather2";
	rename -uid "B9D3D611-D341-1469-AB01-53957D68D1BF";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialHarnessSpewFeather3";
	rename -uid "43558B31-3D4A-EEF6-255B-CC9C2CC95E44";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialHarnessSpewFuzz";
	rename -uid "055BA8C7-4C40-59C7-B755-7EB716285886";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessSpewFuzzMatrix";
	rename -uid "45ECFCBB-824A-23DE-D461-BA8811561102";
	setAttr ".re" -type "float2" 167 91 ;
	setAttr ".of" -type "float2" 0.48980713 0.66348267 ;
	setAttr ".r" -7;
createNode noise -n "MaterialHarnessSpewColony";
	rename -uid "0D1F097F-DA4C-BDFF-C6B5-C29BDAAE941F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 3;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialHarnessSpewColonyMatrix";
	rename -uid "DE899D00-3D42-B826-2BCE-A8A125266E94";
	setAttr ".re" -type "float2" 10 13 ;
	setAttr ".of" -type "float2" 0.87887573 0.66151428 ;
	setAttr ".r" -7;
createNode noise -n "MaterialHarnessSpewSupportTooth";
	rename -uid "14B9513A-994A-49D5-FFFF-14BEDFD47112";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHarnessSpewSupportToothMatrix";
	rename -uid "C2AC8B78-7A40-1C41-CA8B-6BB5BA8A5292";
	setAttr ".re" -type "float2" 70 33 ;
	setAttr ".of" -type "float2" 0.91331482 0.39039612 ;
	setAttr ".r" -7;
createNode plusMinusAverage -n "MaterialHarnessSpewCaught";
	rename -uid "220BA8F0-3346-DF1E-ACC2-F6A15158E980";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessSpewCaught0";
	rename -uid "C9057C8A-BB4C-AF7B-98C8-96B3037FC7C0";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialHarnessSpewCaught1";
	rename -uid "AD4CB5EF-AB4B-1475-9DC5-4ABC417DA82D";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialHarnessSpewCaught2";
	rename -uid "6B7E914A-624F-C4CE-9D58-F69DA6AA300D";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialHarnessSpewIsland";
	rename -uid "09691244-EA48-2149-205B-4CA564E251A3";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessSpewIsland0";
	rename -uid "9634D609-3B49-E1BF-E2FB-BFA3D5EC4CCD";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialHarnessSpewIsland1";
	rename -uid "6D31EABD-B44B-590F-DCF6-6082E426AE71";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialHarnessSpewIsland2";
	rename -uid "585E3B97-BE4C-2F16-2303-AF915930E251";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialHarnessSpewScales";
	rename -uid "DEB1F7C0-BE44-C54D-082E-B68EBF90C32A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".in" yes;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialHarnessSpewScalesMatrix";
	rename -uid "D2A232D9-AC4B-E7E7-DE85-688DE393308B";
	setAttr ".re" -type "float2" 50 153 ;
	setAttr ".of" -type "float2" 0.34846497 0.6111145 ;
	setAttr ".r" -7;
createNode plusMinusAverage -n "MaterialHarnessSpewCrystal";
	rename -uid "A67BEFD0-FD41-9B80-CE5F-D7847C59198A";
	setAttr -s 4 ".i1[3]"  0.2;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessSpewCrystal0";
	rename -uid "2CA484FE-3244-06BB-62E3-9F96E8629E03";
	setAttr ".i2" 0.68;
createNode multDL -n "MaterialHarnessSpewCrystal1";
	rename -uid "BD80C1A4-4448-93D1-C5E2-E9857DE24F51";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialHarnessSpewCrystal2";
	rename -uid "20A26471-8849-85B2-D877-8DB4230DD80B";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialHarnessSpewLipids";
	rename -uid "3BEF3A98-7943-53C6-C023-7F89CCC6053A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessSpewLipids0";
	rename -uid "EFD706CF-D946-98CB-EA50-1A80A00A4230";
	setAttr ".i2" 0.63;
createNode multDL -n "MaterialHarnessSpewLipids1";
	rename -uid "47F65B2E-BD43-C6F7-ECA6-F19C78F66E32";
	setAttr ".i2" 0.37;
createNode plusMinusAverage -n "MaterialHarnessSpewDryCoat";
	rename -uid "32D56A88-0D47-BB93-7964-8EAB0ED7CD66";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialHarnessSpewDryCoat0";
	rename -uid "47C2B60C-9E4B-87F4-48EA-1EA93A52683C";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialHarnessSpewDryCoat1";
	rename -uid "79EEA322-9E49-70D9-B5F4-5C8800C4396D";
	setAttr ".i2" 0.58;
createNode plusMinusAverage -n "MaterialHarnessSpewHaze";
	rename -uid "EE4C9020-364A-CFBA-633C-CBA455583C22";
	setAttr -s 4 ".i1[3]"  0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialHarnessSpewHaze0";
	rename -uid "DFF9BD17-374B-B07E-C7A4-20BB979FF32B";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialHarnessSpewHaze1";
	rename -uid "363EE2A0-F54D-C1EA-1CA3-A2A58D33402F";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialHarnessSpewHaze2";
	rename -uid "DC5BF3A0-5F4A-9541-9B8A-B9A18A17B15D";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialHarnessSpewAdhering";
	rename -uid "9D433BB3-3B48-8B77-5C6D-2A9A6063ABF1";
createNode clamp -n "MaterialHarnessSpewOccupiedLimit";
	rename -uid "BC5106A9-A94E-4775-3243-7387779AF7EB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialHarnessSpewOccupied";
	rename -uid "D7FFBDAA-D341-7F5F-0436-85A1E3B7F4C0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.21600000560283661;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.40400001406669617;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialHarnessSpewColourInputLimit";
	rename -uid "E57FEE69-F64E-7F08-E8CC-F5B685018927";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialHarnessSpewReliefInputLimit";
	rename -uid "0EA8B375-564C-B2EF-88FD-ECB2A4AAECB4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialHarnessSpewFinishInputLimit";
	rename -uid "22588F9A-F04B-FA51-998F-1CAF8169188D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialHarnessSpewBody";
	rename -uid "EB11ED38-734F-02D6-AC8D-55ABF0940DC0";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.090841711 0.054480277 0.031896032 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.24228112 0.17144111 0.11697067 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.47353148 0.40197778 0.28744084 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.838799 0.76815116 0.58407843 ;
createNode ramp -n "MaterialHarnessSpewFinish";
	rename -uid "36015852-914B-7D35-E985-35996DB7AF8C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.465 0.465 0.465 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.28 0.28 0.28 ;
createNode ramp -n "MaterialHarnessSpewFieldSection";
	rename -uid "3C9DDE26-544D-C450-A3C8-BBA4AB46BE9D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialHarnessSpew";
	rename -uid "DE3D717D-2241-4E32-1512-5E8CED473441";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 7.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.018099999999999998 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 30.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.44 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.154 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4210000038146973;
	setAttr ".specular_anisotropy" 0.075999997556209564;
	setAttr ".subsurface" 0.20999999344348907;
	setAttr ".subsurface_scale" 0.0241;
	setAttr ".coat" 0.13600000739097595;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [7.2, 14.1, 0.018099999999999998], \"componentUuid\": \"fda47e20-5293-5c0f-a843-772f53c0168b\", \"composition\": \"Waxy pale surface deposit\", \"coverageMode\": \"cutout\", \"depthCm\": 0.018099999999999998, \"digest\": \"46b80ac98c8c8e4adcdcbf94eacdc47b2c142da041264c38dac2168c142c3503\", \"domain\": \"surfaceHeight\", \"evidence\": \"White surface deposits can also be fatty bloom. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface bloom\", \"fineMm\": 0.154, \"finish\": \"Low waxy gloss and pale edges\", \"heightCm\": 14.1, \"high\": 0.65, \"ior\": 1.421, \"key\": \"HarnessSpew\", \"largeMm\": 30.7, \"layerUuid\": \"cf532b5a-71b1-5d4c-b597-f60790e62a66\", \"liquid\": false, \"low\": 0.28, \"midMm\": 2.44, \"name\": \"Pale fatty bloom on belting\", \"objectUuid\": \"ffd4f508-e5d2-598f-b6c1-99d3bd5a4bfa\", \"offset\": 0.73, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Near a return bend on dressed leather\", \"placementRules\": {\"opposite\": null, \"phase\": \"bloom\", \"pores\": \"unresolved\", \"position\": [0.73, 0.51, 0.369, 0.521], \"profile\": {\"angle\": -7, \"aspect\": 1.476, \"count\": 8, \"fibre\": 4.11, \"fray\": 0.094, \"threshold\": 0.31, \"warp\": 0.137}, \"seat\": \"0e2f3d32-e397-51c8-b2c3-67b0da4fdf78\", \"side\": 1, \"support\": {\"asset\": \"LeatherBelting\", \"book\": \"Tannery\", \"digest\": \"3fbbbd036583735aa6b3516d54c134ac57ad4ed1e016c5e4dfb271afc0e1bb28\", \"kind\": \"support\", \"uuid\": \"b5cc471d-60de-508a-b39e-7afe2be3f30a\"}}, \"process\": \"study_fungus_wax\", \"runs\": 8, \"settings\": {\"anisotropy\": 0.076, \"coat\": 0.136, \"subsurface\": 0.21, \"subsurfaceMm\": 0.241}, \"sources\": [\"https://www.canada.ca/en/conservation-institute/services/conservation-preservation-publications/canadian-conservation-institute-notes/removing-mould-leather.html\", \"https://www.canada.ca/en/conservation-institute/services/conservation-preservation-publications/canadian-conservation-institute-notes/care-alum-vegetable-mineral-leather.html\"], \"structure\": \"Amorphous haze and minute scales\", \"tones\": [\"554232\", \"877360\", \"b7aa92\", \"ece3c9\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"6547ba1b-291c-5922-a52d-d6092713dd69\", \"warpFraction\": 0.137, \"widthCm\": 7.2}");
createNode bump2d -n "MaterialHarnessSpewImpression";
	rename -uid "7AD4BDEA-0144-F6CD-DBC3-5DACD986362B";
	setAttr ".bd" 0.01810000091791153;
createNode shadingEngine -n "MaterialHarnessSpewCasting";
	rename -uid "AA492CFC-934D-394E-DD27-43BFDAF3A5A3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "8F9037AA-DF41-26DD-D0B5-20A5433CB908";
createNode polyCube -n "polyCube11";
	rename -uid "482AAC05-C54F-D296-6114-BC9E4979DCB9";
	setAttr ".w" 7.2;
	setAttr ".h" 1.584;
	setAttr ".d" 14.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel11";
	rename -uid "3FEBCF0B-3048-EDA4-4AC8-80BCEAD0CC7F";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialHarnessSpewRead";
	rename -uid "75A873D7-C04D-EB12-C40A-25ACD35CE866";
createNode ramp -n "MaterialBuffDotsBreadth";
	rename -uid "599DC438-364D-DC9F-DB99-3E9E5C8CF0C9";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBuffDotsBreadthFrame";
	rename -uid "02420AE2-B643-6CB0-DE48-0BB135089818";
createNode ramp -n "MaterialBuffDotsLength";
	rename -uid "30D811F7-C54B-A142-1ADD-34A94C4920E5";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBuffDotsLengthFrame";
	rename -uid "6530F6F7-2140-AB8D-F0DD-36BA34AEFC7E";
createNode noise -n "MaterialBuffDotsColourCloud";
	rename -uid "D1FAA989-BB42-D328-892D-94B77A5CDB40";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBuffDotsColourCloudMatrix";
	rename -uid "B57EB6B8-394B-B3A9-6857-0FB5A82F71FB";
	setAttr ".re" -type "float2" 5 4 ;
	setAttr ".of" -type "float2" 0.97792053 0.30497742 ;
createNode noise -n "MaterialBuffDotsVelour";
	rename -uid "B5483CB2-F34E-21B4-F232-A19D942714ED";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBuffDotsVelourMatrix";
	rename -uid "4411CB6D-0842-FA20-EBE1-C7AFC4643602";
	setAttr ".re" -type "float2" 31 21 ;
	setAttr ".of" -type "float2" 0.29795837 0.22784424 ;
createNode noise -n "MaterialBuffDotsFinalTooth";
	rename -uid "EF2FD4A3-EB46-45B1-C2E8-92A855A066CF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBuffDotsFinalToothMatrix";
	rename -uid "B333307C-D142-B467-E508-DFAE4C80A2BF";
	setAttr ".re" -type "float2" 849 683 ;
	setAttr ".of" -type "float2" 0.19978333 0.84350586 ;
createNode plusMinusAverage -n "MaterialBuffDotsFold";
	rename -uid "709999E9-FC4C-94FA-5F03-49B34CA4EC1B";
	setAttr -s 4 ".i1[3]"  -0.1008;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBuffDotsFold0";
	rename -uid "B387012B-E448-5104-1B47-1A953AE5DA64";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBuffDotsFold1";
	rename -uid "F9DEE6A5-6846-E019-D1EE-518FC9C36BCB";
	setAttr ".i2" 0.1659;
createNode multDL -n "MaterialBuffDotsFold2";
	rename -uid "8BF67761-0A4E-9D27-6C93-62BD48F7BE50";
	setAttr ".i2" 0.0357;
createNode plusMinusAverage -n "MaterialBuffDotsIrregularPatchX";
	rename -uid "4059680F-6E40-EE0A-96DD-01802E6123AA";
	setAttr -s 3 ".i1[2]"  -0.69646496;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBuffDotsIrregularPatchX0";
	rename -uid "B648E192-7245-697A-2204-02B9C185B71B";
	setAttr ".i2" 2.0688608236161974;
createNode multDL -n "MaterialBuffDotsIrregularPatchX1";
	rename -uid "C7EDD2CD-DB46-2815-A264-51B179FCAF9C";
	setAttr ".i2" -0.51582493731272439;
createNode plusMinusAverage -n "MaterialBuffDotsIrregularPatchY";
	rename -uid "ED096759-B947-8072-F1F5-2991F64B7088";
	setAttr -s 3 ".i1[2]"  -1.81459773;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBuffDotsIrregularPatchY0";
	rename -uid "873609B2-DF48-C66E-0B2F-65ACADCBC1CC";
	setAttr ".i2" 0.64340929680762693;
createNode multDL -n "MaterialBuffDotsIrregularPatchY1";
	rename -uid "6C88CB92-4642-790D-29E5-889D7317563C";
	setAttr ".i2" 2.5805737400957351;
createNode multDL -n "MaterialBuffDotsIrregularPatchUU";
	rename -uid "13AB413C-CF4B-1E34-E480-40972A0605FF";
createNode multDL -n "MaterialBuffDotsIrregularPatchVV";
	rename -uid "6E159FD1-B949-E21C-54A4-3CA38DA81950";
createNode plusMinusAverage -n "MaterialBuffDotsIrregularPatchRadius";
	rename -uid "34D1717C-E84E-4010-A2D4-32B94FE88A56";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBuffDotsIrregularPatchRadius0";
	rename -uid "566CBA7F-3F41-8AFB-807A-8395BD8FF824";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBuffDotsIrregularPatchRadius1";
	rename -uid "DAE32481-104C-1B2F-A461-3C87AD985635";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBuffDotsFeather";
	rename -uid "CE81B1D1-1F47-41D2-F62A-4C9BE20A6593";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBuffDotsFeather0";
	rename -uid "6735BE48-AE46-80DD-A2F1-798A8911710D";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialBuffDotsFeather1";
	rename -uid "96B8217A-A143-D585-188F-9287E2BE9F89";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialBuffDotsFeather2";
	rename -uid "5BD73E03-B842-E89D-463B-2DB61E865B84";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialBuffDotsFeather3";
	rename -uid "46026671-E541-625B-9F32-9B8708919C56";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialBuffDotsFuzz";
	rename -uid "A49D68B2-F44B-1D3B-21C3-A293459A70C9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBuffDotsFuzzMatrix";
	rename -uid "53CDFD04-8C4E-48D5-C1FE-DD980D73BE27";
	setAttr ".re" -type "float2" 303 76 ;
	setAttr ".of" -type "float2" 0.79885864 0.29504395 ;
	setAttr ".r" -14;
createNode noise -n "MaterialBuffDotsColony";
	rename -uid "650BDEC6-C341-5FCF-3501-858D156E0D65";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBuffDotsColonyMatrix";
	rename -uid "F34F71B5-D140-5103-8E54-D8AAC24FE80F";
	setAttr ".re" -type "float2" 31 23 ;
	setAttr ".of" -type "float2" 0.83538818 0.11369324 ;
	setAttr ".r" -14;
createNode noise -n "MaterialBuffDotsSupportTooth";
	rename -uid "56A22689-9141-5AD4-2647-F1A2BA823F1C";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBuffDotsSupportToothMatrix";
	rename -uid "A9D62A08-EF48-CA32-F4D2-47AC6E87A220";
	setAttr ".re" -type "float2" 37 13 ;
	setAttr ".of" -type "float2" 0.73629761 0.69967651 ;
	setAttr ".r" -14;
createNode plusMinusAverage -n "MaterialBuffDotsCaught";
	rename -uid "73CC8086-8A41-0955-4077-76B930A18EB4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBuffDotsCaught0";
	rename -uid "35FE2DC8-414C-CFDF-490D-BAB09FBF660D";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialBuffDotsCaught1";
	rename -uid "F0EA272B-AA42-2620-3066-92859F7AB402";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialBuffDotsCaught2";
	rename -uid "2C7FC34A-0D4C-46B9-B722-AA9595779F41";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialBuffDotsIsland";
	rename -uid "090B3833-7D46-3560-44AE-2E954BE79DCC";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBuffDotsIsland0";
	rename -uid "15621CD8-7E44-9840-CDC5-C9AC74313DC1";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialBuffDotsIsland1";
	rename -uid "9FB26850-8F46-3498-E945-A9B1938BF1BA";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialBuffDotsIsland2";
	rename -uid "BA2A9821-5349-2B4B-03BA-7981A7296329";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialBuffDotsFilament";
	rename -uid "FE2F4761-314B-84B7-3FAB-64A56396EF7B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBuffDotsFilamentMatrix";
	rename -uid "41D43250-014C-39E6-04A7-D497762F76BC";
	setAttr ".re" -type "float2" 193 126 ;
	setAttr ".of" -type "float2" 0.12654114 0.64627075 ;
	setAttr ".r" 7;
createNode plusMinusAverage -n "MaterialBuffDotsTuft";
	rename -uid "5C7A00BF-6949-DBDD-9EBB-B8B740A24CBE";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBuffDotsTuft0";
	rename -uid "76F73E5F-E44F-0CAF-5A41-798A14B1E601";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialBuffDotsTuft1";
	rename -uid "12E502FB-EA4E-04E9-5723-C49277536935";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialBuffDotsTuft2";
	rename -uid "482B5363-1B43-B41A-3BFD-38B486092F29";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialBuffDotsBunches";
	rename -uid "B9E363AE-464C-8DFB-1F77-4D957756FD04";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBuffDotsBunches0";
	rename -uid "AA222AC8-B543-913D-AA82-95B14351CB0C";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialBuffDotsBunches1";
	rename -uid "65614DED-EF4B-F3AA-A9CB-628CE8BBDC9D";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialBuffDotsBunches2";
	rename -uid "9D1DE2D1-014F-7EC6-839E-A4A63C9F1C0A";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialBuffDotsSpots";
	rename -uid "EB535668-8947-7CC9-7163-8A83C7C20C0B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBuffDotsSpots0";
	rename -uid "DBE886FF-9F4D-5A25-0AC6-A8A7AFC12ABE";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialBuffDotsSpots1";
	rename -uid "B469F2F2-544B-F703-F3B8-FB84E2AF9E69";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialBuffDotsSpots2";
	rename -uid "FB605FF1-0544-9C42-699D-4983AB27FA97";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialBuffDotsVariegation";
	rename -uid "8BFCA9E8-CA49-0559-2FDF-76BD7C696731";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBuffDotsVariegation0";
	rename -uid "1EE459DF-4C48-73EB-D742-2883A1A91C7E";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialBuffDotsVariegation1";
	rename -uid "5C7C2114-414E-4C4A-A7C0-21A19764F614";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialBuffDotsVariegation2";
	rename -uid "16F25F2A-3E44-A87E-9917-FD83D20A8206";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialBuffDotsVariegation3";
	rename -uid "F87467DF-B341-B260-8960-12A55B3ED61F";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialBuffDotsAdhering";
	rename -uid "1816AEEF-E849-9CFD-6B46-6A9C17E9494E";
createNode clamp -n "MaterialBuffDotsOccupiedLimit";
	rename -uid "A7A3B66C-0D45-0514-0874-E28FD6660DD9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBuffDotsOccupied";
	rename -uid "9D1E88FE-4846-E53D-57FE-A4915EA24C28";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.41899999976158142;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5429999828338623;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialBuffDotsColourInputLimit";
	rename -uid "B8E0C657-744F-6CE7-755A-3880C49D671A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBuffDotsReliefInputLimit";
	rename -uid "40F1CB27-CF4F-BF24-CF56-D0968D2D15A5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBuffDotsFinishInputLimit";
	rename -uid "E337BE19-EF4F-33D8-C69C-A39E60CD0F8E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBuffDotsBody";
	rename -uid "FC819EC9-4644-333E-26E4-10A82F6E721A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.0043914421 0.0033465358 0.0030352699 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.013702083 0.0091340588 0.0074990322 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.034339808 0.023153367 0.013702083 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.11193243 0.08021982 0.049706567 ;
createNode ramp -n "MaterialBuffDotsFinish";
	rename -uid "77023CD8-2B4A-8F4B-FDB0-2396A75514C7";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.64499998 0.64499998 0.64499998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
createNode ramp -n "MaterialBuffDotsFieldSection";
	rename -uid "01679BE0-B94E-F6FF-4B40-1A97E54B54F2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBuffDots";
	rename -uid "173EAD58-0D4C-957B-74E9-1DAD06409130";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0221 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 21.33 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.23 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.119 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4630000591278076;
	setAttr ".specular_anisotropy" 0.045000001788139343;
	setAttr ".subsurface" 0.039999999105930328;
	setAttr ".subsurface_scale" 0.015;
	setAttr ".coat" 0.016000000759959221;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [10.1, 9.1, 0.0221], \"componentUuid\": \"8c71970f-eb19-552a-8fb1-7787f119b3b7\", \"composition\": \"Spot colonies above pale dressed leather\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0221, \"digest\": \"79b3e7b512579b39f9715a0953a80d12784a5eb56386b9570ee49a06402c79f5\", \"domain\": \"surfaceHeight\", \"evidence\": \"Dark colonies in separated small spots. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.119, \"finish\": \"Black and warm brown over the pale hide\", \"heightCm\": 9.1, \"high\": 0.89, \"ior\": 1.463, \"key\": \"BuffDots\", \"largeMm\": 21.33, \"layerUuid\": \"40cfe8fb-093c-5260-a810-3460bc0d380b\", \"liquid\": false, \"low\": 0.4, \"midMm\": 3.23, \"name\": \"Black dots on light calf\", \"objectUuid\": \"6275d38a-159a-5f8d-9f66-55efe8948718\", \"offset\": 0.482, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Small separated patches in a protected flap\", \"placementRules\": {\"opposite\": null, \"phase\": \"settled\", \"pores\": \"unresolved\", \"position\": [0.482, 0.583, 0.469, 0.376], \"profile\": {\"angle\": -14, \"aspect\": 1.25, \"count\": 6, \"fibre\": 2.6, \"fray\": 0.062, \"threshold\": 0.481, \"warp\": 0.21}, \"seat\": \"e5b29a6f-bca5-5481-8a37-05c6c93455a0\", \"side\": 1, \"support\": {\"asset\": \"Calfskin\", \"book\": \"Tannery\", \"digest\": \"a8cd5532eb9230d848ae358823744ebbc7a742876f1afb80233a13d071b7e700\", \"kind\": \"support\", \"uuid\": \"8439034b-2757-509f-8db9-ce91e110e37f\"}}, \"process\": \"study_fungus_fleck\", \"runs\": 6, \"settings\": {\"anisotropy\": 0.045, \"coat\": 0.016, \"subsurface\": 0.04, \"subsurfaceMm\": 0.15}, \"sources\": [\"https://www.canada.ca/en/conservation-institute/services/conservation-preservation-publications/canadian-conservation-institute-notes/care-alum-vegetable-mineral-leather.html\", \"https://www.canada.ca/en/conservation-institute/services/conservation-preservation-publications/canadian-conservation-institute-notes/removing-mould-leather.html\"], \"structure\": \"Scattered dots with a shallow irregular surround\", \"tones\": [\"0e0b0a\", \"1f1815\", \"342a1f\", \"5e503f\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"2d1b49d4-dd1a-51fc-b65f-93c29f52158d\", \"warpFraction\": 0.21, \"widthCm\": 10.1}");
createNode bump2d -n "MaterialBuffDotsImpression";
	rename -uid "79BB5990-5043-A08C-5631-AC826A14EDCC";
	setAttr ".bd" 0.022099999710917473;
createNode shadingEngine -n "MaterialBuffDotsCasting";
	rename -uid "BECB7610-C542-191A-2654-209F415CFECD";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "A640918D-7D4E-A68C-BD62-A98F775171B4";
createNode polyCube -n "polyCube12";
	rename -uid "A4991261-8547-C691-68CA-3D88522006EA";
	setAttr ".w" 10.1;
	setAttr ".h" 2.002;
	setAttr ".d" 9.1;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel12";
	rename -uid "84C9A6A7-924F-8593-870D-04A41C3838C4";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBuffDotsRead";
	rename -uid "4542B96F-F24C-E48F-0752-C8840D1A43A1";
createNode ramp -n "MaterialEndpaperStainBreadth";
	rename -uid "0CF5EF5C-2E47-F8D0-F24D-C79DBC4808BC";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialEndpaperStainBreadthFrame";
	rename -uid "77481DED-5D47-5D31-FBA1-1381865DA121";
createNode ramp -n "MaterialEndpaperStainLength";
	rename -uid "4ABF7448-AC44-1313-33E9-47937051A940";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialEndpaperStainLengthFrame";
	rename -uid "A053853A-C540-673A-190C-2C9A441AF253";
createNode noise -n "MaterialEndpaperStainColourCloud";
	rename -uid "51168B07-DE47-8CD3-A6B6-B29F8363F04B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialEndpaperStainColourCloudMatrix";
	rename -uid "A7AB7D47-6544-49FA-C1DB-E29A18CBAD36";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.45196533 0.82302856 ;
createNode noise -n "MaterialEndpaperStainVelour";
	rename -uid "A57F2BA6-F945-6BEC-95B5-DE9E48164764";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialEndpaperStainVelourMatrix";
	rename -uid "D945E29F-154F-60C1-2DF3-6B98867730D8";
	setAttr ".re" -type "float2" 23 14 ;
	setAttr ".of" -type "float2" 0.072311401 0.79165649 ;
createNode noise -n "MaterialEndpaperStainFinalTooth";
	rename -uid "1EA97291-6546-CA27-711E-E09B94176B1F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialEndpaperStainFinalToothMatrix";
	rename -uid "690295E3-6046-CDB5-485F-73AF8033F076";
	setAttr ".re" -type "float2" 1264 903 ;
	setAttr ".of" -type "float2" 0.46827698 0.49803162 ;
createNode plusMinusAverage -n "MaterialEndpaperStainFold";
	rename -uid "7263D76A-7F48-0733-1664-C9BDFD281319";
	setAttr -s 4 ".i1[3]"  -0.083999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialEndpaperStainFold0";
	rename -uid "2C29BDED-6F41-BB3A-2597-2E8D97ADB3C4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialEndpaperStainFold1";
	rename -uid "4FDC923C-B84C-EC28-A0B6-4693787AEAE9";
	setAttr ".i2" 0.13824999999999998;
createNode multDL -n "MaterialEndpaperStainFold2";
	rename -uid "FF962B1E-7A49-8BD0-3A15-1BA3BE788025";
	setAttr ".i2" 0.02975;
createNode plusMinusAverage -n "MaterialEndpaperStainIrregularPatchX";
	rename -uid "1E7223E4-9244-4BEE-7557-EA8623DB2032";
	setAttr -s 3 ".i1[2]"  -0.68100357;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialEndpaperStainIrregularPatchX0";
	rename -uid "08C2F6E9-BF4D-0E94-1E92-CE80AD683101";
	setAttr ".i2" 3.5842293906810032;
createNode multDL -n "MaterialEndpaperStainIrregularPatchX1";
	rename -uid "7FB610EB-2F4D-372D-5F8A-29B319E0A55B";
createNode plusMinusAverage -n "MaterialEndpaperStainIrregularPatchY";
	rename -uid "0B8765F6-C34E-18A3-996C-49A0EA58F537";
	setAttr -s 3 ".i1[2]"  -1.018181801;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialEndpaperStainIrregularPatchY0";
	rename -uid "EB079BB1-E14D-C8AA-D543-D99B394CD030";
createNode multDL -n "MaterialEndpaperStainIrregularPatchY1";
	rename -uid "F8C793DA-654F-0824-62EE-2B81D744CA0F";
	setAttr ".i2" 1.8181818181818181;
createNode multDL -n "MaterialEndpaperStainIrregularPatchUU";
	rename -uid "EDAC485B-8248-8F23-0CF3-81BC50E98E9A";
createNode multDL -n "MaterialEndpaperStainIrregularPatchVV";
	rename -uid "B1B31334-094B-B87F-B5A7-CB852532C940";
createNode plusMinusAverage -n "MaterialEndpaperStainIrregularPatchRadius";
	rename -uid "E4CAC611-4A44-B2B8-0098-CAA345A7201E";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialEndpaperStainIrregularPatchRadius0";
	rename -uid "75F44245-2F42-15A6-7416-CC98885C8309";
	setAttr ".i2" 1;
createNode multDL -n "MaterialEndpaperStainIrregularPatchRadius1";
	rename -uid "7BDA6508-F944-C50D-8458-1C8E1307717A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialEndpaperStainFeather";
	rename -uid "4517B91A-AB41-4E79-BFAB-43B6B069851D";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialEndpaperStainFeather0";
	rename -uid "485B7474-D844-F561-58AE-FBA210DBD9AA";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialEndpaperStainFeather1";
	rename -uid "0DB3C82B-7244-3518-480E-6A91882D7B90";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialEndpaperStainFeather2";
	rename -uid "86F5F177-F547-3B03-4C45-C2847623F04B";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialEndpaperStainFeather3";
	rename -uid "FF7D5A11-834C-3569-6620-C98B5C82C9A6";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialEndpaperStainFuzz";
	rename -uid "2EAD1625-A746-C731-B767-6E996D34A92B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialEndpaperStainFuzzMatrix";
	rename -uid "30208DED-9B47-2F18-D5A0-76B557FB466A";
	setAttr ".re" -type "float2" 301 67 ;
	setAttr ".of" -type "float2" 0.11845398 0.32388306 ;
createNode noise -n "MaterialEndpaperStainColony";
	rename -uid "DF3C2853-A44F-85E0-4539-849986AEAB2A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialEndpaperStainColonyMatrix";
	rename -uid "7D9090FD-A14D-3DB6-5D4D-50AB4BFA1AA9";
	setAttr ".re" -type "float2" 23 16 ;
	setAttr ".of" -type "float2" 0.54333496 0.92927551 ;
createNode noise -n "MaterialEndpaperStainSupportTooth";
	rename -uid "743AC0BF-8C4C-92E6-B5BD-6BADFD9C7FDC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialEndpaperStainSupportToothMatrix";
	rename -uid "C6C94134-7245-3D1C-C0F9-F7A21FB33511";
	setAttr ".re" -type "float2" 56 11 ;
	setAttr ".of" -type "float2" 0.51248169 0.426651 ;
createNode plusMinusAverage -n "MaterialEndpaperStainCaught";
	rename -uid "29B199AE-6748-D95B-73BC-0A8ECBFEDAFB";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialEndpaperStainCaught0";
	rename -uid "EAE1A601-7B4F-6B44-0B6D-F3A397B0DA1B";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialEndpaperStainCaught1";
	rename -uid "DAFDF878-3B4A-F545-0A59-18B404CD0591";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialEndpaperStainCaught2";
	rename -uid "9C1CB955-BD47-596B-BAF4-AEA39A6F5BE5";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialEndpaperStainIsland";
	rename -uid "A664A269-674C-CACB-C48F-CBA328212000";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialEndpaperStainIsland0";
	rename -uid "FA618611-0245-352E-E596-1594D0C35D7C";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialEndpaperStainIsland1";
	rename -uid "86C10D32-E54D-6C0F-D9D6-6ABDA993C7FA";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialEndpaperStainIsland2";
	rename -uid "0CE29737-FA4A-7139-DFBA-4D9BE6BA3DD5";
	setAttr ".i2" 0.59;
createNode plusMinusAverage -n "MaterialEndpaperStainRust";
	rename -uid "58BF91EA-684D-CE3A-ED6A-67A7C899445C";
	setAttr -s 4 ".i1[3]"  0.015;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialEndpaperStainRust0";
	rename -uid "0175CE42-6840-BFEF-AE9C-D49AFE552AF8";
	setAttr ".i2" 0.73;
createNode multDL -n "MaterialEndpaperStainRust1";
	rename -uid "CFB89483-9842-649D-9E0F-98B50795057C";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialEndpaperStainRust2";
	rename -uid "AE837C6B-074E-F959-2A12-5288DB553584";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialEndpaperStainPaper";
	rename -uid "CE41CD73-0741-6539-CAE5-8E93704A087D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialEndpaperStainPaper0";
	rename -uid "C768CA82-944F-D99E-1D38-73966C28B020";
	setAttr ".i2" 0.91;
createNode multDL -n "MaterialEndpaperStainPaper1";
	rename -uid "0F3733A3-DF4C-C252-138D-C680BB7CE9DA";
	setAttr ".i2" 0.09;
createNode plusMinusAverage -n "MaterialEndpaperStainSize";
	rename -uid "29799058-C54B-712B-C8DE-798B4BE167CB";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialEndpaperStainSize0";
	rename -uid "1988FF0C-F94C-91FA-6EEF-478921E5AE67";
	setAttr ".i2" 0.67;
createNode multDL -n "MaterialEndpaperStainSize1";
	rename -uid "0EDDD917-4E47-1620-3D18-56B49D3394F3";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "MaterialEndpaperStainHalos";
	rename -uid "2D14261B-FB4F-BD72-E9B6-D897485B5CF2";
	setAttr -s 4 ".i1[3]"  0.91000003;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialEndpaperStainHalos0";
	rename -uid "1AA62EFD-1A45-AA86-506A-3B91BC5AE746";
	setAttr ".i2" -0.78;
createNode multDL -n "MaterialEndpaperStainHalos1";
	rename -uid "CD919F47-824A-AF5E-8027-0099B751B391";
	setAttr ".i2" -0.49;
createNode multDL -n "MaterialEndpaperStainHalos2";
	rename -uid "F1CE991C-5646-838A-EE57-A48687F7CFDE";
	setAttr ".i2" -0.05;
createNode multDL -n "MaterialEndpaperStainAdhering";
	rename -uid "9CFAE2F2-EF41-37D8-F003-8BB193BA46B9";
createNode clamp -n "MaterialEndpaperStainOccupiedLimit";
	rename -uid "42541BB8-7E45-6170-C155-0F8743017300";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialEndpaperStainOccupied";
	rename -uid "4B1BC6EA-934C-54C1-7F88-BEA10FD61E8B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.17499999701976776;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.36700001358985901;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialEndpaperStainColourInputLimit";
	rename -uid "FFE91F69-1144-4CAB-E9A6-22B78B3E09BD";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialEndpaperStainReliefInputLimit";
	rename -uid "66FC3BE6-3E4F-3635-311B-53BA7F5A73C4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialEndpaperStainFinishInputLimit";
	rename -uid "EEA6A980-E548-C35F-61B4-0BAA0B734D06";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialEndpaperStainBody";
	rename -uid "087FC47E-E34D-87C8-FF3D-4CBA96EEEA1C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.059511237 0.011612245 0.0033465358 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.17144111 0.036889449 0.0080231931 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.38642943 0.13286832 0.025186859 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.55834037 0.28314874 0.086500458 ;
createNode ramp -n "MaterialEndpaperStainFinish";
	rename -uid "76516EAE-A340-224A-78F8-03A15098222A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.64499998 0.64499998 0.64499998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
createNode ramp -n "MaterialEndpaperStainFieldSection";
	rename -uid "E2E06414-6E41-41A2-3FBA-C8A16E617213";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialEndpaperStain";
	rename -uid "0B527301-2D47-4D49-5F75-F18FD071DD2C";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0039 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 29 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 4.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.087 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4630000591278076;
	setAttr ".specular_anisotropy" 0.045000001788139343;
	setAttr ".subsurface" 0.039999999105930328;
	setAttr ".subsurface_scale" 0.015;
	setAttr ".coat" 0.016000000759959221;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [11.0, 8.8, 0.0039], \"componentUuid\": \"1195b236-d15d-5d0a-9368-e05f7bfc4b26\", \"composition\": \"Ochre-brown staining within sizing\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0039, \"digest\": \"a7cc08f739a034f1e249278f84462ae7adcd1fec272439e53dc2942f0d857d0f\", \"domain\": \"surfaceHeight\", \"evidence\": \"Brown speckles have more than one possible origin. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Unattributed spotting\", \"fineMm\": 0.087, \"finish\": \"Soft reddish brown deeply inked cores\", \"heightCm\": 8.8, \"high\": 0.89, \"ior\": 1.463, \"key\": \"EndpaperStain\", \"largeMm\": 29, \"layerUuid\": \"b904a1e8-f80f-54ac-8af6-b213b314f21b\", \"liquid\": false, \"low\": 0.4, \"midMm\": 4.7, \"name\": \"Rag paper, foxed corners\", \"objectUuid\": \"46f34894-b7b3-5cd1-b9ed-d5cda7aa0e10\", \"offset\": 0.19, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"At the lower outside corner of an endpaper\", \"placementRules\": {\"opposite\": null, \"phase\": \"unknown cause\", \"pores\": \"unresolved\", \"position\": [0.19, 0.56, 0.279, 0.55], \"profile\": {\"angle\": 0, \"aspect\": 1.18, \"count\": 5, \"fibre\": 4.21, \"fray\": 0.096, \"threshold\": 0.271, \"warp\": 0.175}, \"seat\": \"bec472c6-bd2e-5b2e-b3b8-1af222e52d70\", \"side\": 1, \"support\": {\"asset\": \"LaidRagPaper\", \"book\": \"Bindery\", \"digest\": \"851e281038a5573d1ff09860847328c9a86e69dbefa5bf0fbf216ca50dae65a0\", \"kind\": \"support\", \"uuid\": \"bfe237c2-4acd-5339-8ae3-fbc8d7f0d89d\"}}, \"process\": \"study_fungus_fox\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.045, \"coat\": 0.016, \"subsurface\": 0.04, \"subsurfaceMm\": 0.15}, \"sources\": [\"https://www.moma.org/research/conservation/conservation-faq\"], \"structure\": \"Broken dotted stain, visible paper grain\", \"tones\": [\"451c0b\", \"733616\", \"a7662c\", \"c59153\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"272ea6c1-9c82-5239-8c88-80e1afd821f1\", \"warpFraction\": 0.175, \"widthCm\": 11.0}");
createNode bump2d -n "MaterialEndpaperStainImpression";
	rename -uid "62A22DB5-AE45-2119-3AE2-E99EC1DB6FEB";
	setAttr ".bd" 0.0038999998942017555;
createNode shadingEngine -n "MaterialEndpaperStainCasting";
	rename -uid "65798A6A-1444-99F2-3CAD-739BD575CD53";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "7034F2C3-E749-36B7-944D-1FB44C22B19C";
createNode polyCube -n "polyCube13";
	rename -uid "D1598BAA-F845-E0A7-04E7-C9979BE4983F";
	setAttr ".w" 11;
	setAttr ".h" 1.9360000000000002;
	setAttr ".d" 8.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel13";
	rename -uid "65FDDDC2-8C4B-49CE-587F-46B15C6B3BDB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialEndpaperStainRead";
	rename -uid "61436DCA-A947-CCCA-BBC7-99A752CB0A36";
createNode ramp -n "MaterialScripFleckBreadth";
	rename -uid "453D1D27-4B42-1264-1BB5-BD91D0BA8905";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialScripFleckBreadthFrame";
	rename -uid "8DBA782E-E645-C7A8-7821-EFBD9707A279";
createNode ramp -n "MaterialScripFleckLength";
	rename -uid "63417F9C-6043-D499-7756-7EB67403762F";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialScripFleckLengthFrame";
	rename -uid "BE79926E-CD41-A58C-598C-7DBC01C1437A";
createNode noise -n "MaterialScripFleckColourCloud";
	rename -uid "4636EF86-8646-A539-E7C8-0BBF93AF4DDB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialScripFleckColourCloudMatrix";
	rename -uid "04543D89-8745-BAA3-4D62-61824A8FA5D4";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.48735046 0.82493591 ;
createNode noise -n "MaterialScripFleckVelour";
	rename -uid "327C96B3-C940-2C88-B59E-5785578FEE67";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialScripFleckVelourMatrix";
	rename -uid "01B66102-E84A-2C09-54F1-07B5C9A02626";
	setAttr ".re" -type "float2" 29 33 ;
	setAttr ".of" -type "float2" 0.59117126 0.31835938 ;
createNode noise -n "MaterialScripFleckFinalTooth";
	rename -uid "93D6B033-2043-70F9-EBB3-509666610042";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialScripFleckFinalToothMatrix";
	rename -uid "D256AA1C-E544-1431-5419-50BE011B2C2D";
	setAttr ".re" -type "float2" 855 1193 ;
	setAttr ".of" -type "float2" 0.025878906 0.22267151 ;
createNode plusMinusAverage -n "MaterialScripFleckFold";
	rename -uid "2C6EC1D5-D247-79DA-89EC-41BB0E838A17";
	setAttr -s 4 ".i1[3]"  -0.05424;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialScripFleckFold0";
	rename -uid "B78D6FC4-4147-1583-4E2C-6FA4B5FF1516";
	setAttr ".i2" 1;
createNode multDL -n "MaterialScripFleckFold1";
	rename -uid "77C46D87-934C-D60D-06D0-CFBD0FD1F679";
	setAttr ".i2" 0.08927;
createNode multDL -n "MaterialScripFleckFold2";
	rename -uid "92DB171B-7540-DB11-F642-76BDD5BD4593";
	setAttr ".i2" 0.01921;
createNode plusMinusAverage -n "MaterialScripFleckIrregularPatchX";
	rename -uid "63273043-4B4D-D0E2-A1D1-0498E0333F08";
	setAttr -s 3 ".i1[2]"  -1.070474982;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialScripFleckIrregularPatchX0";
	rename -uid "9F683173-A040-9989-D52C-D9907A70042C";
	setAttr ".i2" 2.1308972857550019;
createNode multDL -n "MaterialScripFleckIrregularPatchX1";
	rename -uid "04CB8804-3F4D-6428-20D6-218AC64301BC";
	setAttr ".i2" 0.074412572926441309;
createNode plusMinusAverage -n "MaterialScripFleckIrregularPatchY";
	rename -uid "F4BE1681-D240-795A-227E-C0ACC99D596D";
	setAttr -s 3 ".i1[2]"  -1.5048492;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialScripFleckIrregularPatchY0";
	rename -uid "4F86A3FE-7B45-0D2E-B66B-94B37AF806F5";
	setAttr ".i2" -0.092817810378991936;
createNode multDL -n "MaterialScripFleckIrregularPatchY1";
	rename -uid "51F138C7-1D46-6045-2033-C0840605777E";
	setAttr ".i2" 2.6579543271784463;
createNode multDL -n "MaterialScripFleckIrregularPatchUU";
	rename -uid "97BC9B27-F14F-7089-A607-BAB5CC180A99";
createNode multDL -n "MaterialScripFleckIrregularPatchVV";
	rename -uid "D18F729E-6B48-8FCE-01D9-5B8105096F1B";
createNode plusMinusAverage -n "MaterialScripFleckIrregularPatchRadius";
	rename -uid "750BE0E2-514D-87EB-72DB-3FA50FFCD4AC";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialScripFleckIrregularPatchRadius0";
	rename -uid "52888B71-E749-E590-A8DC-E49F53130573";
	setAttr ".i2" 1;
createNode multDL -n "MaterialScripFleckIrregularPatchRadius1";
	rename -uid "50A88E29-1C4A-138A-B0EF-1991DEB56F04";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialScripFleckFeather";
	rename -uid "364DD1E9-C042-5371-329F-5EA0CB400F6C";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialScripFleckFeather0";
	rename -uid "743D812B-3B45-870C-CE69-67BE384513D9";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialScripFleckFeather1";
	rename -uid "30747664-CF47-A6FC-64F1-17A6F74340EE";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialScripFleckFeather2";
	rename -uid "B4636FC3-AD42-CFF9-E4CF-E9AB3ED7D3B4";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialScripFleckFeather3";
	rename -uid "6C5E3E54-6446-CC65-8EE5-79BC3910B4C0";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialScripFleckFuzz";
	rename -uid "60AE96FE-704A-3207-115F-978488BEA650";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 5;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialScripFleckFuzzMatrix";
	rename -uid "D4F32EF0-0541-2FB5-8DBD-B598A9A4F335";
	setAttr ".re" -type "float2" 122 53 ;
	setAttr ".of" -type "float2" 0.54176331 0.066604614 ;
	setAttr ".r" 2;
createNode noise -n "MaterialScripFleckColony";
	rename -uid "D5F368ED-EE4C-296A-BEF0-D6B3EF20D337";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialScripFleckColonyMatrix";
	rename -uid "9E4985A0-F749-4ED4-EE79-4C9FBB8AE573";
	setAttr ".re" -type "float2" 29 42 ;
	setAttr ".of" -type "float2" 0.057800293 0.46409607 ;
	setAttr ".r" 2;
createNode noise -n "MaterialScripFleckSupportTooth";
	rename -uid "E35A6CC7-1C42-0002-9270-8895A30FBBBB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 35;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialScripFleckSupportToothMatrix";
	rename -uid "2B5096A6-2040-4089-FCE6-62BE5A88F534";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.97903442 0.63807678 ;
	setAttr ".r" 2;
createNode plusMinusAverage -n "MaterialScripFleckCaught";
	rename -uid "965713A2-4247-CF6B-539C-12A2CC567D43";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialScripFleckCaught0";
	rename -uid "882C28B3-F04B-1E8D-F37D-0D81129B7946";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialScripFleckCaught1";
	rename -uid "F8849DA8-0C4A-91F1-9CBF-51A4BD40ED33";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialScripFleckCaught2";
	rename -uid "D9E710D6-4D40-116E-6709-1BA2780F29A4";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialScripFleckIsland";
	rename -uid "686AC79F-984A-EF5F-2A87-E99827DAB381";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialScripFleckIsland0";
	rename -uid "8B2DD8A8-7441-789E-3953-5FA1DBA28ADF";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialScripFleckIsland1";
	rename -uid "390F9CC9-3B4E-F400-25DF-EA8AAAA9279F";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialScripFleckIsland2";
	rename -uid "6C6BB72A-844B-6392-C3B0-839BB1DBC539";
	setAttr ".i2" 0.59;
createNode plusMinusAverage -n "MaterialScripFleckRust";
	rename -uid "8650278B-F741-0A7B-162C-2AB09221A5EB";
	setAttr -s 4 ".i1[3]"  0.015;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialScripFleckRust0";
	rename -uid "1DA13847-3540-6848-B78B-7FB0734B3660";
	setAttr ".i2" 0.73;
createNode multDL -n "MaterialScripFleckRust1";
	rename -uid "1DA4E1DE-A546-392A-F2AF-9490597EB99C";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialScripFleckRust2";
	rename -uid "9C47BD30-9043-D150-FD1D-C7A8F126D81C";
	setAttr ".i2" 0.19;
createNode plusMinusAverage -n "MaterialScripFleckPaper";
	rename -uid "2C62F3A8-D648-8FEE-87FC-73BAE1D5402E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialScripFleckPaper0";
	rename -uid "D65891C8-2F4D-9EBD-FE0E-0193FCAFDEC2";
	setAttr ".i2" 0.91;
createNode multDL -n "MaterialScripFleckPaper1";
	rename -uid "CBC56E46-5445-B63C-72F0-6BBB94AF62CE";
	setAttr ".i2" 0.09;
createNode plusMinusAverage -n "MaterialScripFleckSize";
	rename -uid "69D50C26-0644-FD5D-D516-B09E11F95813";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialScripFleckSize0";
	rename -uid "694012A8-8549-2E0A-F862-67B91FB96975";
	setAttr ".i2" 0.67;
createNode multDL -n "MaterialScripFleckSize1";
	rename -uid "444D841B-2146-D4F9-4646-78B4682DF054";
	setAttr ".i2" 0.33;
createNode plusMinusAverage -n "MaterialScripFleckHalos";
	rename -uid "BCF26058-EA4A-28CF-AF63-7BA83E4474FC";
	setAttr -s 4 ".i1[3]"  0.91000003;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialScripFleckHalos0";
	rename -uid "EDB6551C-EB44-98BD-A680-8890A24201E2";
	setAttr ".i2" -0.78;
createNode multDL -n "MaterialScripFleckHalos1";
	rename -uid "23F72DFD-5549-C7E4-FC7D-C696E6C15B0B";
	setAttr ".i2" -0.49;
createNode multDL -n "MaterialScripFleckHalos2";
	rename -uid "D0845004-2046-F7C5-1770-EC96E29BB489";
	setAttr ".i2" -0.05;
createNode multDL -n "MaterialScripFleckAdhering";
	rename -uid "EC9CDDD8-0C44-E588-5CC4-6DB80A28C145";
createNode clamp -n "MaterialScripFleckOccupiedLimit";
	rename -uid "570DE8AA-BB40-8F74-8499-2D926B60EF6E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialScripFleckOccupied";
	rename -uid "D0A0554F-FE41-D58B-0E87-0B878B54AA0D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.27099999785423279;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.50700002908706665;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialScripFleckColourInputLimit";
	rename -uid "CE264E8B-124D-30B7-27A2-EABAEA463CAF";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialScripFleckReliefInputLimit";
	rename -uid "A35B5D15-9F48-4FDD-450E-35B51436B534";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialScripFleckFinishInputLimit";
	rename -uid "A3DDE9EE-CD4F-F35F-5CB1-D192B57D78DD";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialScripFleckBody";
	rename -uid "191F9FA7-344C-CAE3-3703-CEB0A113A504";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.11443537 0.016807375 0.0043914421 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.29177064 0.051269457 0.017641954 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.46778381 0.14995979 0.033104766 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.66538727 0.3712377 0.14126329 ;
createNode ramp -n "MaterialScripFleckFinish";
	rename -uid "1AC1E418-9348-6DA0-13C5-28A4304EDAE0";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.64499998 0.64499998 0.64499998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.40000001 0.40000001 0.40000001 ;
createNode ramp -n "MaterialScripFleckFieldSection";
	rename -uid "6E15998D-2C43-7AB5-F395-26962C393034";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialScripFleck";
	rename -uid "2EDD69D9-F841-B0A9-CFFF-B58EE0F13CC4";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 14.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.0024000000000000002 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 32 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.21 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.11 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4630000591278076;
	setAttr ".specular_anisotropy" 0.045000001788139343;
	setAttr ".subsurface" 0.039999999105930328;
	setAttr ".subsurface_scale" 0.015;
	setAttr ".coat" 0.016000000759959221;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [9.4, 14.7, 0.0024000000000000002], \"componentUuid\": \"1d19a91d-9e7f-5a3e-abf5-76323efbdd80\", \"composition\": \"Sparse red-brown spots\", \"coverageMode\": \"cutout\", \"depthCm\": 0.0024000000000000002, \"digest\": \"04e650ac4541da40dea5af954e970092ea14e2cad6b6dca32f9311fee2669141\", \"domain\": \"surfaceHeight\", \"evidence\": \"Brown speckles have more than one possible origin. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Unattributed spotting\", \"fineMm\": 0.11, \"finish\": \"Stained fibre beneath the sheen of sizing\", \"heightCm\": 14.7, \"high\": 0.89, \"ior\": 1.463, \"key\": \"ScripFleck\", \"largeMm\": 32, \"layerUuid\": \"f1702d5a-eee3-5b79-9e70-ce06750ddd35\", \"liquid\": false, \"low\": 0.4, \"midMm\": 3.21, \"name\": \"Letter paper, rust spots\", \"objectUuid\": \"e4b82470-8149-5491-a83f-82e28c914f2f\", \"offset\": 0.482, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"An enclosed fold near a previously damp edge\", \"placementRules\": {\"opposite\": null, \"phase\": \"unknown cause\", \"pores\": \"unresolved\", \"position\": [0.482, 0.583, 0.469, 0.376], \"profile\": {\"angle\": 2, \"aspect\": 1.09, \"count\": 5, \"fibre\": 3.15, \"fray\": 0.118, \"threshold\": 0.389, \"warp\": 0.113}, \"seat\": \"62ffc708-0424-5df0-8141-40cbbd8baeb6\", \"side\": 1, \"support\": {\"asset\": \"SizedWritingPaper\", \"book\": \"Bindery\", \"digest\": \"d287f493a37fbb75f05ae3d2326b459211aa6c5400bfcce7a6a3dc7b00b5d248\", \"kind\": \"support\", \"uuid\": \"96707d03-0bfc-5a38-8199-18eed59092b3\"}}, \"process\": \"study_fungus_fox\", \"runs\": 5, \"settings\": {\"anisotropy\": 0.045, \"coat\": 0.016, \"subsurface\": 0.04, \"subsurfaceMm\": 0.15}, \"sources\": [\"https://www.moma.org/research/conservation/conservation-faq\"], \"structure\": \"Sparse discrete halos follow the fold\", \"tones\": [\"5f230e\", \"934024\", \"b66c33\", \"d5a469\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"06f109c7-e99c-51be-850b-2d670c5e6118\", \"warpFraction\": 0.113, \"widthCm\": 9.4}");
createNode bump2d -n "MaterialScripFleckImpression";
	rename -uid "B4D3CFF6-3F4E-EB96-1F9C-2E9501A749E5";
	setAttr ".bd" 0.0024000001139938831;
createNode shadingEngine -n "MaterialScripFleckCasting";
	rename -uid "2C94A244-3945-2480-D38E-F0BAEA753B83";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "1ECBD3E7-834D-02E3-C6A9-C3A8842681D2";
createNode polyCube -n "polyCube14";
	rename -uid "9359658A-F34F-B732-4016-9DB87E36A8E1";
	setAttr ".w" 9.4;
	setAttr ".h" 2.068;
	setAttr ".d" 14.7;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel14";
	rename -uid "B9324C32-B044-00E3-61F0-26BE19770FCA";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialScripFleckRead";
	rename -uid "37D64FE7-8842-F00A-10DF-B692652E97CE";
createNode ramp -n "MaterialFlockPatchBreadth";
	rename -uid "688A3EF0-634B-D60E-DA54-2BBC0AD17047";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialFlockPatchBreadthFrame";
	rename -uid "4B42A3FC-904C-D6EB-647A-2C9B7751A1AF";
createNode ramp -n "MaterialFlockPatchLength";
	rename -uid "90C802E2-5748-8962-4ECA-18BC60DCF4A1";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialFlockPatchLengthFrame";
	rename -uid "00E6728D-4447-725D-9561-19B0CB66692A";
createNode noise -n "MaterialFlockPatchColourCloud";
	rename -uid "1D3531E4-FA40-DA6A-7A25-FF8D4325AD94";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 3;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialFlockPatchColourCloudMatrix";
	rename -uid "28A68D5B-4049-BA2D-E0A0-D9A0C085EB1B";
	setAttr ".of" -type "float2" 0.31411743 0.22209167 ;
createNode noise -n "MaterialFlockPatchVelour";
	rename -uid "61205C03-F841-DF33-D7A6-8698639F32F9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialFlockPatchVelourMatrix";
	rename -uid "1F3D2321-844F-C352-0B52-3CBE57077B19";
	setAttr ".re" -type "float2" 17 16 ;
	setAttr ".of" -type "float2" 0.11410522 0.21101379 ;
createNode noise -n "MaterialFlockPatchFinalTooth";
	rename -uid "603F7309-574C-3550-9FAF-EA856E3B11D9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialFlockPatchFinalToothMatrix";
	rename -uid "37BF5E1A-3645-1805-0867-D5A204EE2828";
	setAttr ".re" -type "float2" 283 311 ;
	setAttr ".of" -type "float2" 0.56404114 0.76213074 ;
createNode plusMinusAverage -n "MaterialFlockPatchFold";
	rename -uid "E5BCF7C5-1340-A774-9FFD-A3A082D38B91";
	setAttr -s 4 ".i1[3]"  -0.065279998;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialFlockPatchFold0";
	rename -uid "C93D3C87-1049-8C13-06A7-38815650D9DB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialFlockPatchFold1";
	rename -uid "04F827BE-B24B-635A-CA2F-88BDD9D04F54";
	setAttr ".i2" 0.10744000000000001;
createNode multDL -n "MaterialFlockPatchFold2";
	rename -uid "D1F699DC-8C4D-B186-DED5-F39964505054";
	setAttr ".i2" 0.02312;
createNode plusMinusAverage -n "MaterialFlockPatchIrregularPatchX";
	rename -uid "3D5BFD98-904E-7105-CBC7-FBABEF0F75CD";
	setAttr -s 3 ".i1[2]"  -0.75063789;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialFlockPatchIrregularPatchX0";
	rename -uid "D62C8265-5E49-ECBF-FA23-649A07A5E988";
	setAttr ".i2" 3.5820459749788376;
createNode multDL -n "MaterialFlockPatchIrregularPatchX1";
	rename -uid "E91315E3-C047-41C7-8983-989D78554281";
	setAttr ".i2" 0.12508780180107873;
createNode plusMinusAverage -n "MaterialFlockPatchIrregularPatchY";
	rename -uid "03CFFCAD-FB4E-46F0-6DE2-1E8B05482C6C";
	setAttr -s 3 ".i1[2]"  -1.0055053234;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialFlockPatchIrregularPatchY0";
	rename -uid "4E64F805-FC4A-2A44-5974-4283F03C0E8C";
	setAttr ".i2" -0.063453630368183578;
createNode multDL -n "MaterialFlockPatchIrregularPatchY1";
	rename -uid "0FF64882-3944-8BD0-B232-A8A3B73E6CF2";
	setAttr ".i2" 1.8170742309438104;
createNode multDL -n "MaterialFlockPatchIrregularPatchUU";
	rename -uid "85EB92A3-1649-77D1-850E-34BE80A5E504";
createNode multDL -n "MaterialFlockPatchIrregularPatchVV";
	rename -uid "7E5CEAEC-1E49-E456-3146-B58B13808F78";
createNode plusMinusAverage -n "MaterialFlockPatchIrregularPatchRadius";
	rename -uid "B06CF638-574F-5C27-DA4C-3099A557F048";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialFlockPatchIrregularPatchRadius0";
	rename -uid "52F65D77-0140-2EFA-D681-C1AB0C07AC88";
	setAttr ".i2" 1;
createNode multDL -n "MaterialFlockPatchIrregularPatchRadius1";
	rename -uid "569813F5-5C45-016F-E63A-2EBD81801426";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialFlockPatchFeather";
	rename -uid "F1F71891-C14A-DF58-F235-0B802F225B42";
	setAttr -s 5 ".i1[4]"  1.12;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialFlockPatchFeather0";
	rename -uid "111B57F1-D34B-C140-80CE-599EBB13D9B7";
	setAttr ".i2" -0.63;
createNode multDL -n "MaterialFlockPatchFeather1";
	rename -uid "BA9CF381-6D4E-B43A-5A28-ADA733A65030";
	setAttr ".i2" -0.25;
createNode multDL -n "MaterialFlockPatchFeather2";
	rename -uid "F1C1651E-7B4F-6485-CD5A-6CB3FB9E93B0";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialFlockPatchFeather3";
	rename -uid "A573C6B3-9443-4E2E-6835-82A18CAC85EA";
	setAttr ".i2" 0.05;
createNode noise -n "MaterialFlockPatchFuzz";
	rename -uid "A48A615D-714B-FCD6-5FA3-E18C802A5DA3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialFlockPatchFuzzMatrix";
	rename -uid "FCF62A0D-244C-62F0-0384-B5B6DF08DCE0";
	setAttr ".re" -type "float2" 202 69 ;
	setAttr ".of" -type "float2" 0.0021362305 0.72625732 ;
	setAttr ".r" 2;
createNode noise -n "MaterialFlockPatchColony";
	rename -uid "AF0EA9B4-5D44-5472-DE76-C4A030CFDDB8";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.64999997615814209;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialFlockPatchColonyMatrix";
	rename -uid "D495E9A3-024F-28FB-A419-3993CD738F36";
	setAttr ".re" -type "float2" 17 16 ;
	setAttr ".of" -type "float2" 0.51826477 0.0675354 ;
	setAttr ".r" 2;
createNode noise -n "MaterialFlockPatchSupportTooth";
	rename -uid "0EF86352-A74B-B654-E7F9-59A768728BC9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialFlockPatchSupportToothMatrix";
	rename -uid "A5A31B8E-484E-B663-0452-3E89767D2852";
	setAttr ".re" -type "float2" 41 13 ;
	setAttr ".of" -type "float2" 0.084991455 0.049682617 ;
	setAttr ".r" 2;
createNode plusMinusAverage -n "MaterialFlockPatchCaught";
	rename -uid "CAE7265E-6044-B7F8-9810-F5A8A22B1E3F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialFlockPatchCaught0";
	rename -uid "2FD12E1F-FA46-D933-EB39-89A2B67C2180";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialFlockPatchCaught1";
	rename -uid "D00943B1-7846-8D5F-FEDC-BD983DE0AD68";
	setAttr ".i2" 0.32;
createNode multDL -n "MaterialFlockPatchCaught2";
	rename -uid "4B54549C-404D-1178-0F32-B395EADF18F6";
	setAttr ".i2" 0.2;
createNode plusMinusAverage -n "MaterialFlockPatchIsland";
	rename -uid "832BBF95-0B47-FE75-C9EF-8A981CADAC76";
	setAttr -s 4 ".i1[3]"  -0.079000004;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialFlockPatchIsland0";
	rename -uid "C9D47CD6-D24E-E623-1BFF-9C8DB4EB3ED9";
	setAttr ".i2" 0.71;
createNode multDL -n "MaterialFlockPatchIsland1";
	rename -uid "4CC1CC5A-C744-8D7E-AA85-63880A2B1830";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialFlockPatchIsland2";
	rename -uid "C5A98219-A246-F5F7-DF32-3EBCC10CCDC7";
	setAttr ".i2" 0.59;
createNode noise -n "MaterialFlockPatchFilament";
	rename -uid "1D7F02F7-534C-CD6E-5814-5DA8E44443DB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.72000002861022949;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialFlockPatchFilamentMatrix";
	rename -uid "6DA3152D-5040-B4F9-632F-0DABE8E1427E";
	setAttr ".re" -type "float2" 257 154 ;
	setAttr ".of" -type "float2" 0.022964478 0.55947876 ;
	setAttr ".r" 23;
createNode plusMinusAverage -n "MaterialFlockPatchTuft";
	rename -uid "1A5B7167-094F-65E5-745D-32B0F6510C4A";
	setAttr -s 4 ".i1[3]"  0.016000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialFlockPatchTuft0";
	rename -uid "49BB67BE-2F42-7F39-7141-33BCC663F26A";
	setAttr ".i2" 0.89;
createNode multDL -n "MaterialFlockPatchTuft1";
	rename -uid "9CFBD938-864C-49FD-A0F1-9B8A8AA8356E";
	setAttr ".i2" 0.175;
createNode multDL -n "MaterialFlockPatchTuft2";
	rename -uid "4D7933DA-7549-D36A-F571-1BB27A39E816";
	setAttr ".i2" 0.14;
createNode plusMinusAverage -n "MaterialFlockPatchBunches";
	rename -uid "96C95FCC-DE40-596B-7256-2995F1ED0DC0";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialFlockPatchBunches0";
	rename -uid "D230AA16-FA46-A6CA-8517-75A45F23F752";
	setAttr ".i2" 0.45;
createNode multDL -n "MaterialFlockPatchBunches1";
	rename -uid "892A9D63-E842-ED6B-0580-0D8681722F88";
	setAttr ".i2" 0.38;
createNode multDL -n "MaterialFlockPatchBunches2";
	rename -uid "7B2218FC-3343-0BC6-028F-9DB200C6D349";
	setAttr ".i2" 0.17;
createNode plusMinusAverage -n "MaterialFlockPatchSpots";
	rename -uid "B314BD52-6D4F-C9C4-9BE1-7184A923E976";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialFlockPatchSpots0";
	rename -uid "E07D7E77-E14E-8218-85E3-118275343C00";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialFlockPatchSpots1";
	rename -uid "569D8DB9-8146-F391-C498-E7A389D8BB73";
	setAttr ".i2" 0.21;
createNode multDL -n "MaterialFlockPatchSpots2";
	rename -uid "F56EA381-4043-8DCD-D7E8-9A89C48CE628";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "MaterialFlockPatchVariegation";
	rename -uid "1CAB20B3-314C-5036-84EF-648DDE56AA1E";
	setAttr -s 5 ".i1[4]"  0.13600001;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialFlockPatchVariegation0";
	rename -uid "8ADA56E1-7947-250E-6092-AAB501519CBF";
	setAttr ".i2" 0.35;
createNode multDL -n "MaterialFlockPatchVariegation1";
	rename -uid "3CAEF74D-AE45-0D8C-A899-20AD27186377";
	setAttr ".i2" 0.46;
createNode multDL -n "MaterialFlockPatchVariegation2";
	rename -uid "48996688-604C-C50C-1937-788F50E08B67";
	setAttr ".i2" 0.29;
createNode multDL -n "MaterialFlockPatchVariegation3";
	rename -uid "1AF024A1-7047-50CD-0AC5-B9B647F3B396";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialFlockPatchAdhering";
	rename -uid "8BCBCC83-D14C-8251-69FA-8FA92E493751";
createNode clamp -n "MaterialFlockPatchOccupiedLimit";
	rename -uid "928AF28D-4440-17C1-52F7-42A43770EB3F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialFlockPatchOccupied";
	rename -uid "47A919AE-DF4D-898C-AC47-5BB925F48EFF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.2800000011920929;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.45800000429153442;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 1;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode clamp -n "MaterialFlockPatchColourInputLimit";
	rename -uid "C6A850EC-A44B-8789-607D-A0A7B34B4709";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialFlockPatchReliefInputLimit";
	rename -uid "11239A57-9F41-D23E-0BF4-26B2168979F8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialFlockPatchFinishInputLimit";
	rename -uid "3E87B35C-4540-3E56-7C51-2DBD64DA6972";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialFlockPatchBody";
	rename -uid "AEC83FCB-7B42-57F2-D353-6CB4ACBBCCC9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.012983033 0.012983033 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.040915199 0.036889449 0.017641954 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.12477182 0.10224173 0.031896032 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.25818285 0.18447499 0.082282707 ;
createNode ramp -n "MaterialFlockPatchFinish";
	rename -uid "CBAB33D9-9A4B-8081-95A0-9B986D11C574";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.949 0.949 0.949 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.74949998 0.74949998 0.74949998 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialFlockPatchFieldSection";
	rename -uid "5C8D17A8-B64E-3107-FABB-D78111E9CA27";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialFlockPatch";
	rename -uid "707EC585-9E4F-8785-CD75-71920D171A2A";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 20.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.186 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 53.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 9.43 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.29 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.437999963760376;
	setAttr ".specular_anisotropy" 0.27300000190734863;
	setAttr ".subsurface" 0.12600000202655792;
	setAttr ".subsurface_scale" 0.0316;
	setAttr ".coat" 0.010999999940395355;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"Damp\", \"cm\": [16.4, 20.2, 0.186], \"componentUuid\": \"92bde92b-6163-5538-837f-b01987a50e0c\", \"composition\": \"Spotty mould in a flocked paper nap\", \"coverageMode\": \"cutout\", \"depthCm\": 0.186, \"digest\": \"8469fae75564100402ffd0af8f987ee01bf2b3ce126af8556560327bd488bb65\", \"domain\": \"surfaceHeight\", \"evidence\": \"Mottled pale raised patch with tufts following the support. Observed kinds of mark, in local coordinates. Host and mark stay separate. Palette, optical ranges, outline and relief are authored. No diagnosis from appearance alone. No spreading, drying or environmental budget is inferred.\", \"family\": \"Surface mould\", \"fineMm\": 0.29, \"finish\": \"Olive-black in hollow areas, dull ochre tips\", \"heightCm\": 20.2, \"high\": 0.949, \"ior\": 1.438, \"key\": \"FlockPatch\", \"largeMm\": 53.6, \"layerUuid\": \"4cf9d4a0-7e50-58b0-a937-cb21abfd8f79\", \"liquid\": false, \"low\": 0.55, \"midMm\": 9.43, \"name\": \"Wallpaper, patchy dark surface\", \"objectUuid\": \"8972aa70-d6a7-59de-94b3-e5b60c7342eb\", \"offset\": 0.19, \"opacity\": 1.0, \"orientation\": \"+U across the support. +V follows the material length.\", \"placement\": \"Damp seam under a protruding window ledge\", \"placementRules\": {\"opposite\": null, \"phase\": \"damp\", \"pores\": \"unresolved\", \"position\": [0.19, 0.56, 0.279, 0.55], \"profile\": {\"angle\": 2, \"aspect\": 1.32, \"count\": 9, \"fibre\": 3.87, \"fray\": 0.089, \"threshold\": 0.369, \"warp\": 0.136}, \"seat\": \"ca229e49-f045-51d3-8531-f0d6d6053c39\", \"side\": 1, \"support\": {\"asset\": \"FlockWallpaper\", \"book\": \"Haberdashery\", \"digest\": \"15eba2127e6cd31403a6f8b0ed68f1ebb7fe535cda54d5c5e101681b11206e34\", \"kind\": \"support\", \"uuid\": \"7adc3f01-1058-5753-8dbd-e09d8bd2582a\"}}, \"process\": \"study_fungus_tuft\", \"runs\": 9, \"settings\": {\"anisotropy\": 0.273, \"coat\": 0.011, \"subsurface\": 0.126, \"subsurfaceMm\": 0.316}, \"sources\": [\"https://www.archives.gov/preservation/conservation/mold-prevention.html\", \"https://www.canada.ca/en/conservation-institute/services/preventive-conservation/guidelines-collections/textiles-costumes.html\"], \"structure\": \"Soft clusters above cut velvet flock\", \"tones\": [\"1e1e18\", \"393624\", \"635a32\", \"8b7751\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"0c0eafc8-bcaf-53d2-bf7c-4c3e2d05bfdc\", \"warpFraction\": 0.136, \"widthCm\": 16.4}");
createNode bump2d -n "MaterialFlockPatchImpression";
	rename -uid "903891E1-1C44-86A5-6397-9BB84336322D";
	setAttr ".bd" 0.18600000441074371;
createNode shadingEngine -n "MaterialFlockPatchCasting";
	rename -uid "6EF29F6D-FD4E-C32B-E6AA-FC893FC30D85";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "51327A3B-2F44-FC7B-07E8-EEAFE6964E28";
createNode polyCube -n "polyCube15";
	rename -uid "E8F9BEBB-0C4E-0F47-3AD3-BEA9BA5CED45";
	setAttr ".w" 16.4;
	setAttr ".h" 3.6079999999999997;
	setAttr ".d" 20.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel15";
	rename -uid "1215C138-084C-ED9C-1A59-078B243BD563";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialFlockPatchRead";
	rename -uid "2D7672BB-8A4B-F704-90AA-688CEE60C3C9";
createNode script -n "uiConfigurationScriptNode";
	rename -uid "D05584E0-4D41-59AE-9F9F-67959E610B3F";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "93C8E749-264B-9CAE-2F89-4093773FDA86";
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
	setAttr -s 17 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 21 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 921 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 194 ".tx";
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
connectAttr "polyBevel1.out" "MaterialSleeperThreadsCouponShape.i";
connectAttr "polyBevel2.out" "MaterialJointCordsCouponShape.i";
connectAttr "polyBevel3.out" "MaterialArchFanCouponShape.i";
connectAttr "polyBevel4.out" "MaterialBehindSkirtingCouponShape.i";
connectAttr "polyBevel5.out" "MaterialRustPlateCouponShape.i";
connectAttr "polyBevel6.out" "MaterialLedgerMouldCouponShape.i";
connectAttr "polyBevel7.out" "MaterialStairBloomCouponShape.i";
connectAttr "polyBevel8.out" "MaterialHollandFleckCouponShape.i";
connectAttr "polyBevel9.out" "MaterialSackTuftCouponShape.i";
connectAttr "polyBevel10.out" "MaterialHarnessBloomCouponShape.i";
connectAttr "polyBevel11.out" "MaterialHarnessSpewCouponShape.i";
connectAttr "polyBevel12.out" "MaterialBuffDotsCouponShape.i";
connectAttr "polyBevel13.out" "MaterialEndpaperStainCouponShape.i";
connectAttr "polyBevel14.out" "MaterialScripFleckCouponShape.i";
connectAttr "polyBevel15.out" "MaterialFlockPatchCouponShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSleeperThreadsCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialJointCordsCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialArchFanCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBehindSkirtingCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialRustPlateCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialLedgerMouldCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialStairBloomCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialHollandFleckCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSackTuftCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialHarnessBloomCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialHarnessSpewCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBuffDotsCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialEndpaperStainCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialScripFleckCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialFlockPatchCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSleeperThreadsCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialJointCordsCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialArchFanCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBehindSkirtingCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialRustPlateCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialLedgerMouldCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialStairBloomCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialHollandFleckCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSackTuftCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialHarnessBloomCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialHarnessSpewCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBuffDotsCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialEndpaperStainCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialScripFleckCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialFlockPatchCasting.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "MaterialSleeperThreadsBreadthFrame.o" "MaterialSleeperThreadsBreadth.uv"
		;
connectAttr "MaterialSleeperThreadsBreadthFrame.ofs" "MaterialSleeperThreadsBreadth.fs"
		;
connectAttr "MaterialSleeperThreadsLengthFrame.o" "MaterialSleeperThreadsLength.uv"
		;
connectAttr "MaterialSleeperThreadsLengthFrame.ofs" "MaterialSleeperThreadsLength.fs"
		;
connectAttr "MaterialSleeperThreadsColourCloudMatrix.o" "MaterialSleeperThreadsColourCloud.uv"
		;
connectAttr "MaterialSleeperThreadsColourCloudMatrix.ofs" "MaterialSleeperThreadsColourCloud.fs"
		;
connectAttr "MaterialSleeperThreadsVelourMatrix.o" "MaterialSleeperThreadsVelour.uv"
		;
connectAttr "MaterialSleeperThreadsVelourMatrix.ofs" "MaterialSleeperThreadsVelour.fs"
		;
connectAttr "MaterialSleeperThreadsFinalToothMatrix.o" "MaterialSleeperThreadsFinalTooth.uv"
		;
connectAttr "MaterialSleeperThreadsFinalToothMatrix.ofs" "MaterialSleeperThreadsFinalTooth.fs"
		;
connectAttr "MaterialSleeperThreadsFold0.o" "MaterialSleeperThreadsFold.i1[0]";
connectAttr "MaterialSleeperThreadsFold1.o" "MaterialSleeperThreadsFold.i1[1]";
connectAttr "MaterialSleeperThreadsFold2.o" "MaterialSleeperThreadsFold.i1[2]";
connectAttr "MaterialSleeperThreadsBreadth.ocr" "MaterialSleeperThreadsFold0.i1"
		;
connectAttr "MaterialSleeperThreadsColourCloud.ocr" "MaterialSleeperThreadsFold1.i1"
		;
connectAttr "MaterialSleeperThreadsVelour.ocr" "MaterialSleeperThreadsFold2.i1";
connectAttr "MaterialSleeperThreadsIrregularPatchX0.o" "MaterialSleeperThreadsIrregularPatchX.i1[0]"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchX1.o" "MaterialSleeperThreadsIrregularPatchX.i1[1]"
		;
connectAttr "MaterialSleeperThreadsFold.o1" "MaterialSleeperThreadsIrregularPatchX0.i1"
		;
connectAttr "MaterialSleeperThreadsLength.ocr" "MaterialSleeperThreadsIrregularPatchX1.i1"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchY0.o" "MaterialSleeperThreadsIrregularPatchY.i1[0]"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchY1.o" "MaterialSleeperThreadsIrregularPatchY.i1[1]"
		;
connectAttr "MaterialSleeperThreadsFold.o1" "MaterialSleeperThreadsIrregularPatchY0.i1"
		;
connectAttr "MaterialSleeperThreadsLength.ocr" "MaterialSleeperThreadsIrregularPatchY1.i1"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchX.o1" "MaterialSleeperThreadsIrregularPatchUU.i1"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchX.o1" "MaterialSleeperThreadsIrregularPatchUU.i2"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchY.o1" "MaterialSleeperThreadsIrregularPatchVV.i1"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchY.o1" "MaterialSleeperThreadsIrregularPatchVV.i2"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchRadius0.o" "MaterialSleeperThreadsIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchRadius1.o" "MaterialSleeperThreadsIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchUU.o" "MaterialSleeperThreadsIrregularPatchRadius0.i1"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchVV.o" "MaterialSleeperThreadsIrregularPatchRadius1.i1"
		;
connectAttr "MaterialSleeperThreadsFeather0.o" "MaterialSleeperThreadsFeather.i1[0]"
		;
connectAttr "MaterialSleeperThreadsFeather1.o" "MaterialSleeperThreadsFeather.i1[1]"
		;
connectAttr "MaterialSleeperThreadsFeather2.o" "MaterialSleeperThreadsFeather.i1[2]"
		;
connectAttr "MaterialSleeperThreadsFeather3.o" "MaterialSleeperThreadsFeather.i1[3]"
		;
connectAttr "MaterialSleeperThreadsIrregularPatchRadius.o1" "MaterialSleeperThreadsFeather0.i1"
		;
connectAttr "MaterialSleeperThreadsVelour.ocr" "MaterialSleeperThreadsFeather1.i1"
		;
connectAttr "MaterialSleeperThreadsColourCloud.ocr" "MaterialSleeperThreadsFeather2.i1"
		;
connectAttr "MaterialSleeperThreadsFinalTooth.ocr" "MaterialSleeperThreadsFeather3.i1"
		;
connectAttr "MaterialSleeperThreadsFuzzMatrix.o" "MaterialSleeperThreadsFuzz.uv"
		;
connectAttr "MaterialSleeperThreadsFuzzMatrix.ofs" "MaterialSleeperThreadsFuzz.fs"
		;
connectAttr "MaterialSleeperThreadsStem0.o" "MaterialSleeperThreadsStem.i1[0]";
connectAttr "MaterialSleeperThreadsFold.o1" "MaterialSleeperThreadsStem0.i1";
connectAttr "MaterialSleeperThreadsStem.o1" "MaterialSleeperThreadsLongFork.i1";
connectAttr "MaterialSleeperThreadsLength.ocr" "MaterialSleeperThreadsLongFork.i2"
		;
connectAttr "MaterialSleeperThreadsWanderMatrix.o" "MaterialSleeperThreadsWander.uv"
		;
connectAttr "MaterialSleeperThreadsWanderMatrix.ofs" "MaterialSleeperThreadsWander.fs"
		;
connectAttr "MaterialSleeperThreadsCordAxis0.o" "MaterialSleeperThreadsCordAxis.i1[0]"
		;
connectAttr "MaterialSleeperThreadsCordAxis1.o" "MaterialSleeperThreadsCordAxis.i1[1]"
		;
connectAttr "MaterialSleeperThreadsCordAxis2.o" "MaterialSleeperThreadsCordAxis.i1[2]"
		;
connectAttr "MaterialSleeperThreadsStem.o1" "MaterialSleeperThreadsCordAxis0.i1"
		;
connectAttr "MaterialSleeperThreadsLongFork.o" "MaterialSleeperThreadsCordAxis1.i1"
		;
connectAttr "MaterialSleeperThreadsWander.ocr" "MaterialSleeperThreadsCordAxis2.i1"
		;
connectAttr "MaterialSleeperThreadsCordAxis.o1" "MaterialSleeperThreadsThickCordsLimit.ipr"
		;
connectAttr "MaterialSleeperThreadsThickCordsLimit.opr" "MaterialSleeperThreadsThickCords.v"
		;
connectAttr "MaterialSleeperThreadsSideForks0.o" "MaterialSleeperThreadsSideForks.i1[0]"
		;
connectAttr "MaterialSleeperThreadsSideForks1.o" "MaterialSleeperThreadsSideForks.i1[1]"
		;
connectAttr "MaterialSleeperThreadsSideForks2.o" "MaterialSleeperThreadsSideForks.i1[2]"
		;
connectAttr "MaterialSleeperThreadsCordAxis.o1" "MaterialSleeperThreadsSideForks0.i1"
		;
connectAttr "MaterialSleeperThreadsLength.ocr" "MaterialSleeperThreadsSideForks1.i1"
		;
connectAttr "MaterialSleeperThreadsColourCloud.ocr" "MaterialSleeperThreadsSideForks2.i1"
		;
connectAttr "MaterialSleeperThreadsSideForks.o1" "MaterialSleeperThreadsFineCordsLimit.ipr"
		;
connectAttr "MaterialSleeperThreadsFineCordsLimit.opr" "MaterialSleeperThreadsFineCords.v"
		;
connectAttr "MaterialSleeperThreadsFineCords.ocr" "MaterialSleeperThreadsThreadlets.i1"
		;
connectAttr "MaterialSleeperThreadsColourCloud.ocr" "MaterialSleeperThreadsThreadlets.i2"
		;
connectAttr "MaterialSleeperThreadsFibrous0.o" "MaterialSleeperThreadsFibrous.i1[0]"
		;
connectAttr "MaterialSleeperThreadsFibrous1.o" "MaterialSleeperThreadsFibrous.i1[1]"
		;
connectAttr "MaterialSleeperThreadsFibrous2.o" "MaterialSleeperThreadsFibrous.i1[2]"
		;
connectAttr "MaterialSleeperThreadsFibrous3.o" "MaterialSleeperThreadsFibrous.i1[3]"
		;
connectAttr "MaterialSleeperThreadsFibrous4.o" "MaterialSleeperThreadsFibrous.i1[4]"
		;
connectAttr "MaterialSleeperThreadsThreadlets.o" "MaterialSleeperThreadsFibrous0.i1"
		;
connectAttr "MaterialSleeperThreadsThickCords.ocr" "MaterialSleeperThreadsFibrous1.i1"
		;
connectAttr "MaterialSleeperThreadsFuzz.ocr" "MaterialSleeperThreadsFibrous2.i1"
		;
connectAttr "MaterialSleeperThreadsWander.ocr" "MaterialSleeperThreadsFibrous3.i1"
		;
connectAttr "MaterialSleeperThreadsFinalTooth.ocr" "MaterialSleeperThreadsFibrous4.i1"
		;
connectAttr "MaterialSleeperThreadsFibrous.o1" "MaterialSleeperThreadsLimited.i1"
		;
connectAttr "MaterialSleeperThreadsFeather.o1" "MaterialSleeperThreadsLimited.i2"
		;
connectAttr "MaterialSleeperThreadsLimited.o" "MaterialSleeperThreadsOccupiedLimit.ipr"
		;
connectAttr "MaterialSleeperThreadsOccupiedLimit.opr" "MaterialSleeperThreadsOccupied.v"
		;
connectAttr "MaterialSleeperThreadsPaleThreads0.o" "MaterialSleeperThreadsPaleThreads.i1[0]"
		;
connectAttr "MaterialSleeperThreadsPaleThreads1.o" "MaterialSleeperThreadsPaleThreads.i1[1]"
		;
connectAttr "MaterialSleeperThreadsPaleThreads2.o" "MaterialSleeperThreadsPaleThreads.i1[2]"
		;
connectAttr "MaterialSleeperThreadsPaleThreads3.o" "MaterialSleeperThreadsPaleThreads.i1[3]"
		;
connectAttr "MaterialSleeperThreadsColourCloud.ocr" "MaterialSleeperThreadsPaleThreads0.i1"
		;
connectAttr "MaterialSleeperThreadsFuzz.ocr" "MaterialSleeperThreadsPaleThreads1.i1"
		;
connectAttr "MaterialSleeperThreadsThickCords.ocr" "MaterialSleeperThreadsPaleThreads2.i1"
		;
connectAttr "MaterialSleeperThreadsThreadlets.o" "MaterialSleeperThreadsPaleThreads3.i1"
		;
connectAttr "MaterialSleeperThreadsLifting0.o" "MaterialSleeperThreadsLifting.i1[0]"
		;
connectAttr "MaterialSleeperThreadsLifting1.o" "MaterialSleeperThreadsLifting.i1[1]"
		;
connectAttr "MaterialSleeperThreadsLifting2.o" "MaterialSleeperThreadsLifting.i1[2]"
		;
connectAttr "MaterialSleeperThreadsLifting3.o" "MaterialSleeperThreadsLifting.i1[3]"
		;
connectAttr "MaterialSleeperThreadsColourCloud.ocr" "MaterialSleeperThreadsLifting0.i1"
		;
connectAttr "MaterialSleeperThreadsThickCords.ocr" "MaterialSleeperThreadsLifting1.i1"
		;
connectAttr "MaterialSleeperThreadsThreadlets.o" "MaterialSleeperThreadsLifting2.i1"
		;
connectAttr "MaterialSleeperThreadsFuzz.ocr" "MaterialSleeperThreadsLifting3.i1"
		;
connectAttr "MaterialSleeperThreadsFibreWidth0.o" "MaterialSleeperThreadsFibreWidth.i1[0]"
		;
connectAttr "MaterialSleeperThreadsFibreWidth1.o" "MaterialSleeperThreadsFibreWidth.i1[1]"
		;
connectAttr "MaterialSleeperThreadsFinalTooth.ocr" "MaterialSleeperThreadsFibreWidth0.i1"
		;
connectAttr "MaterialSleeperThreadsThickCords.ocr" "MaterialSleeperThreadsFibreWidth1.i1"
		;
connectAttr "MaterialSleeperThreadsPaleThreads.o1" "MaterialSleeperThreadsColourInputLimit.ipr"
		;
connectAttr "MaterialSleeperThreadsLifting.o1" "MaterialSleeperThreadsReliefInputLimit.ipr"
		;
connectAttr "MaterialSleeperThreadsFibreWidth.o1" "MaterialSleeperThreadsFinishInputLimit.ipr"
		;
connectAttr "MaterialSleeperThreadsColourInputLimit.opr" "MaterialSleeperThreadsBody.v"
		;
connectAttr "MaterialSleeperThreadsFinishInputLimit.opr" "MaterialSleeperThreadsFinish.v"
		;
connectAttr "MaterialSleeperThreadsReliefInputLimit.opr" "MaterialSleeperThreadsFieldSection.v"
		;
connectAttr "MaterialSleeperThreadsBody.oc" "MaterialSleeperThreads.base_color";
connectAttr "MaterialSleeperThreadsFinish.ocr" "MaterialSleeperThreads.specular_roughness"
		;
connectAttr "MaterialSleeperThreadsImpression.o" "MaterialSleeperThreads.n";
connectAttr "MaterialSleeperThreadsBody.oc" "MaterialSleeperThreads.subsurface_color"
		;
connectAttr "MaterialSleeperThreadsOccupied.oc" "MaterialSleeperThreads.opacity"
		;
connectAttr "MaterialSleeperThreadsFieldSection.ocr" "MaterialSleeperThreadsImpression.bv"
		;
connectAttr "MaterialSleeperThreads.out" "MaterialSleeperThreadsCasting.ss";
connectAttr "MaterialSleeperThreadsCouponShape.iog" "MaterialSleeperThreadsCasting.dsm"
		 -na;
connectAttr "MaterialSleeperThreadsCasting.msg" "materialInfo1.sg";
connectAttr "polyCube1.out" "polyBevel1.ip";
connectAttr "MaterialSleeperThreadsCouponShape.wm" "polyBevel1.mp";
connectAttr "MaterialSleeperThreadsFieldSection.ocr" "MaterialSleeperThreadsRead.i1x"
		;
connectAttr "MaterialSleeperThreadsFinish.ocr" "MaterialSleeperThreadsRead.i1y";
connectAttr "MaterialSleeperThreadsOccupied.ocr" "MaterialSleeperThreadsRead.i1z"
		;
connectAttr "MaterialJointCordsBreadthFrame.o" "MaterialJointCordsBreadth.uv";
connectAttr "MaterialJointCordsBreadthFrame.ofs" "MaterialJointCordsBreadth.fs";
connectAttr "MaterialJointCordsLengthFrame.o" "MaterialJointCordsLength.uv";
connectAttr "MaterialJointCordsLengthFrame.ofs" "MaterialJointCordsLength.fs";
connectAttr "MaterialJointCordsColourCloudMatrix.o" "MaterialJointCordsColourCloud.uv"
		;
connectAttr "MaterialJointCordsColourCloudMatrix.ofs" "MaterialJointCordsColourCloud.fs"
		;
connectAttr "MaterialJointCordsVelourMatrix.o" "MaterialJointCordsVelour.uv";
connectAttr "MaterialJointCordsVelourMatrix.ofs" "MaterialJointCordsVelour.fs";
connectAttr "MaterialJointCordsFinalToothMatrix.o" "MaterialJointCordsFinalTooth.uv"
		;
connectAttr "MaterialJointCordsFinalToothMatrix.ofs" "MaterialJointCordsFinalTooth.fs"
		;
connectAttr "MaterialJointCordsFold0.o" "MaterialJointCordsFold.i1[0]";
connectAttr "MaterialJointCordsFold1.o" "MaterialJointCordsFold.i1[1]";
connectAttr "MaterialJointCordsFold2.o" "MaterialJointCordsFold.i1[2]";
connectAttr "MaterialJointCordsBreadth.ocr" "MaterialJointCordsFold0.i1";
connectAttr "MaterialJointCordsColourCloud.ocr" "MaterialJointCordsFold1.i1";
connectAttr "MaterialJointCordsVelour.ocr" "MaterialJointCordsFold2.i1";
connectAttr "MaterialJointCordsIrregularPatchX0.o" "MaterialJointCordsIrregularPatchX.i1[0]"
		;
connectAttr "MaterialJointCordsIrregularPatchX1.o" "MaterialJointCordsIrregularPatchX.i1[1]"
		;
connectAttr "MaterialJointCordsFold.o1" "MaterialJointCordsIrregularPatchX0.i1";
connectAttr "MaterialJointCordsLength.ocr" "MaterialJointCordsIrregularPatchX1.i1"
		;
connectAttr "MaterialJointCordsIrregularPatchY0.o" "MaterialJointCordsIrregularPatchY.i1[0]"
		;
connectAttr "MaterialJointCordsIrregularPatchY1.o" "MaterialJointCordsIrregularPatchY.i1[1]"
		;
connectAttr "MaterialJointCordsFold.o1" "MaterialJointCordsIrregularPatchY0.i1";
connectAttr "MaterialJointCordsLength.ocr" "MaterialJointCordsIrregularPatchY1.i1"
		;
connectAttr "MaterialJointCordsIrregularPatchX.o1" "MaterialJointCordsIrregularPatchUU.i1"
		;
connectAttr "MaterialJointCordsIrregularPatchX.o1" "MaterialJointCordsIrregularPatchUU.i2"
		;
connectAttr "MaterialJointCordsIrregularPatchY.o1" "MaterialJointCordsIrregularPatchVV.i1"
		;
connectAttr "MaterialJointCordsIrregularPatchY.o1" "MaterialJointCordsIrregularPatchVV.i2"
		;
connectAttr "MaterialJointCordsIrregularPatchRadius0.o" "MaterialJointCordsIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialJointCordsIrregularPatchRadius1.o" "MaterialJointCordsIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialJointCordsIrregularPatchUU.o" "MaterialJointCordsIrregularPatchRadius0.i1"
		;
connectAttr "MaterialJointCordsIrregularPatchVV.o" "MaterialJointCordsIrregularPatchRadius1.i1"
		;
connectAttr "MaterialJointCordsFeather0.o" "MaterialJointCordsFeather.i1[0]";
connectAttr "MaterialJointCordsFeather1.o" "MaterialJointCordsFeather.i1[1]";
connectAttr "MaterialJointCordsFeather2.o" "MaterialJointCordsFeather.i1[2]";
connectAttr "MaterialJointCordsFeather3.o" "MaterialJointCordsFeather.i1[3]";
connectAttr "MaterialJointCordsIrregularPatchRadius.o1" "MaterialJointCordsFeather0.i1"
		;
connectAttr "MaterialJointCordsVelour.ocr" "MaterialJointCordsFeather1.i1";
connectAttr "MaterialJointCordsColourCloud.ocr" "MaterialJointCordsFeather2.i1";
connectAttr "MaterialJointCordsFinalTooth.ocr" "MaterialJointCordsFeather3.i1";
connectAttr "MaterialJointCordsFuzzMatrix.o" "MaterialJointCordsFuzz.uv";
connectAttr "MaterialJointCordsFuzzMatrix.ofs" "MaterialJointCordsFuzz.fs";
connectAttr "MaterialJointCordsStem0.o" "MaterialJointCordsStem.i1[0]";
connectAttr "MaterialJointCordsFold.o1" "MaterialJointCordsStem0.i1";
connectAttr "MaterialJointCordsStem.o1" "MaterialJointCordsLongFork.i1";
connectAttr "MaterialJointCordsLength.ocr" "MaterialJointCordsLongFork.i2";
connectAttr "MaterialJointCordsWanderMatrix.o" "MaterialJointCordsWander.uv";
connectAttr "MaterialJointCordsWanderMatrix.ofs" "MaterialJointCordsWander.fs";
connectAttr "MaterialJointCordsCordAxis0.o" "MaterialJointCordsCordAxis.i1[0]";
connectAttr "MaterialJointCordsCordAxis1.o" "MaterialJointCordsCordAxis.i1[1]";
connectAttr "MaterialJointCordsCordAxis2.o" "MaterialJointCordsCordAxis.i1[2]";
connectAttr "MaterialJointCordsStem.o1" "MaterialJointCordsCordAxis0.i1";
connectAttr "MaterialJointCordsLongFork.o" "MaterialJointCordsCordAxis1.i1";
connectAttr "MaterialJointCordsWander.ocr" "MaterialJointCordsCordAxis2.i1";
connectAttr "MaterialJointCordsCordAxis.o1" "MaterialJointCordsThickCordsLimit.ipr"
		;
connectAttr "MaterialJointCordsThickCordsLimit.opr" "MaterialJointCordsThickCords.v"
		;
connectAttr "MaterialJointCordsSideForks0.o" "MaterialJointCordsSideForks.i1[0]"
		;
connectAttr "MaterialJointCordsSideForks1.o" "MaterialJointCordsSideForks.i1[1]"
		;
connectAttr "MaterialJointCordsSideForks2.o" "MaterialJointCordsSideForks.i1[2]"
		;
connectAttr "MaterialJointCordsCordAxis.o1" "MaterialJointCordsSideForks0.i1";
connectAttr "MaterialJointCordsLength.ocr" "MaterialJointCordsSideForks1.i1";
connectAttr "MaterialJointCordsColourCloud.ocr" "MaterialJointCordsSideForks2.i1"
		;
connectAttr "MaterialJointCordsSideForks.o1" "MaterialJointCordsFineCordsLimit.ipr"
		;
connectAttr "MaterialJointCordsFineCordsLimit.opr" "MaterialJointCordsFineCords.v"
		;
connectAttr "MaterialJointCordsFineCords.ocr" "MaterialJointCordsThreadlets.i1";
connectAttr "MaterialJointCordsColourCloud.ocr" "MaterialJointCordsThreadlets.i2"
		;
connectAttr "MaterialJointCordsFibrous0.o" "MaterialJointCordsFibrous.i1[0]";
connectAttr "MaterialJointCordsFibrous1.o" "MaterialJointCordsFibrous.i1[1]";
connectAttr "MaterialJointCordsFibrous2.o" "MaterialJointCordsFibrous.i1[2]";
connectAttr "MaterialJointCordsFibrous3.o" "MaterialJointCordsFibrous.i1[3]";
connectAttr "MaterialJointCordsFibrous4.o" "MaterialJointCordsFibrous.i1[4]";
connectAttr "MaterialJointCordsThreadlets.o" "MaterialJointCordsFibrous0.i1";
connectAttr "MaterialJointCordsThickCords.ocr" "MaterialJointCordsFibrous1.i1";
connectAttr "MaterialJointCordsFuzz.ocr" "MaterialJointCordsFibrous2.i1";
connectAttr "MaterialJointCordsWander.ocr" "MaterialJointCordsFibrous3.i1";
connectAttr "MaterialJointCordsFinalTooth.ocr" "MaterialJointCordsFibrous4.i1";
connectAttr "MaterialJointCordsFibrous.o1" "MaterialJointCordsLimited.i1";
connectAttr "MaterialJointCordsFeather.o1" "MaterialJointCordsLimited.i2";
connectAttr "MaterialJointCordsLimited.o" "MaterialJointCordsOccupiedLimit.ipr";
connectAttr "MaterialJointCordsOccupiedLimit.opr" "MaterialJointCordsOccupied.v"
		;
connectAttr "MaterialJointCordsPaleThreads0.o" "MaterialJointCordsPaleThreads.i1[0]"
		;
connectAttr "MaterialJointCordsPaleThreads1.o" "MaterialJointCordsPaleThreads.i1[1]"
		;
connectAttr "MaterialJointCordsPaleThreads2.o" "MaterialJointCordsPaleThreads.i1[2]"
		;
connectAttr "MaterialJointCordsPaleThreads3.o" "MaterialJointCordsPaleThreads.i1[3]"
		;
connectAttr "MaterialJointCordsColourCloud.ocr" "MaterialJointCordsPaleThreads0.i1"
		;
connectAttr "MaterialJointCordsFuzz.ocr" "MaterialJointCordsPaleThreads1.i1";
connectAttr "MaterialJointCordsThickCords.ocr" "MaterialJointCordsPaleThreads2.i1"
		;
connectAttr "MaterialJointCordsThreadlets.o" "MaterialJointCordsPaleThreads3.i1"
		;
connectAttr "MaterialJointCordsLifting0.o" "MaterialJointCordsLifting.i1[0]";
connectAttr "MaterialJointCordsLifting1.o" "MaterialJointCordsLifting.i1[1]";
connectAttr "MaterialJointCordsLifting2.o" "MaterialJointCordsLifting.i1[2]";
connectAttr "MaterialJointCordsLifting3.o" "MaterialJointCordsLifting.i1[3]";
connectAttr "MaterialJointCordsColourCloud.ocr" "MaterialJointCordsLifting0.i1";
connectAttr "MaterialJointCordsThickCords.ocr" "MaterialJointCordsLifting1.i1";
connectAttr "MaterialJointCordsThreadlets.o" "MaterialJointCordsLifting2.i1";
connectAttr "MaterialJointCordsFuzz.ocr" "MaterialJointCordsLifting3.i1";
connectAttr "MaterialJointCordsFibreWidth0.o" "MaterialJointCordsFibreWidth.i1[0]"
		;
connectAttr "MaterialJointCordsFibreWidth1.o" "MaterialJointCordsFibreWidth.i1[1]"
		;
connectAttr "MaterialJointCordsFinalTooth.ocr" "MaterialJointCordsFibreWidth0.i1"
		;
connectAttr "MaterialJointCordsThickCords.ocr" "MaterialJointCordsFibreWidth1.i1"
		;
connectAttr "MaterialJointCordsPaleThreads.o1" "MaterialJointCordsColourInputLimit.ipr"
		;
connectAttr "MaterialJointCordsLifting.o1" "MaterialJointCordsReliefInputLimit.ipr"
		;
connectAttr "MaterialJointCordsFibreWidth.o1" "MaterialJointCordsFinishInputLimit.ipr"
		;
connectAttr "MaterialJointCordsColourInputLimit.opr" "MaterialJointCordsBody.v";
connectAttr "MaterialJointCordsFinishInputLimit.opr" "MaterialJointCordsFinish.v"
		;
connectAttr "MaterialJointCordsReliefInputLimit.opr" "MaterialJointCordsFieldSection.v"
		;
connectAttr "MaterialJointCordsBody.oc" "MaterialJointCords.base_color";
connectAttr "MaterialJointCordsFinish.ocr" "MaterialJointCords.specular_roughness"
		;
connectAttr "MaterialJointCordsImpression.o" "MaterialJointCords.n";
connectAttr "MaterialJointCordsBody.oc" "MaterialJointCords.subsurface_color";
connectAttr "MaterialJointCordsOccupied.oc" "MaterialJointCords.opacity";
connectAttr "MaterialJointCordsFieldSection.ocr" "MaterialJointCordsImpression.bv"
		;
connectAttr "MaterialJointCords.out" "MaterialJointCordsCasting.ss";
connectAttr "MaterialJointCordsCouponShape.iog" "MaterialJointCordsCasting.dsm" 
		-na;
connectAttr "MaterialJointCordsCasting.msg" "materialInfo2.sg";
connectAttr "polyCube2.out" "polyBevel2.ip";
connectAttr "MaterialJointCordsCouponShape.wm" "polyBevel2.mp";
connectAttr "MaterialJointCordsFieldSection.ocr" "MaterialJointCordsRead.i1x";
connectAttr "MaterialJointCordsFinish.ocr" "MaterialJointCordsRead.i1y";
connectAttr "MaterialJointCordsOccupied.ocr" "MaterialJointCordsRead.i1z";
connectAttr "MaterialArchFanBreadthFrame.o" "MaterialArchFanBreadth.uv";
connectAttr "MaterialArchFanBreadthFrame.ofs" "MaterialArchFanBreadth.fs";
connectAttr "MaterialArchFanLengthFrame.o" "MaterialArchFanLength.uv";
connectAttr "MaterialArchFanLengthFrame.ofs" "MaterialArchFanLength.fs";
connectAttr "MaterialArchFanColourCloudMatrix.o" "MaterialArchFanColourCloud.uv"
		;
connectAttr "MaterialArchFanColourCloudMatrix.ofs" "MaterialArchFanColourCloud.fs"
		;
connectAttr "MaterialArchFanVelourMatrix.o" "MaterialArchFanVelour.uv";
connectAttr "MaterialArchFanVelourMatrix.ofs" "MaterialArchFanVelour.fs";
connectAttr "MaterialArchFanFinalToothMatrix.o" "MaterialArchFanFinalTooth.uv";
connectAttr "MaterialArchFanFinalToothMatrix.ofs" "MaterialArchFanFinalTooth.fs"
		;
connectAttr "MaterialArchFanFold0.o" "MaterialArchFanFold.i1[0]";
connectAttr "MaterialArchFanFold1.o" "MaterialArchFanFold.i1[1]";
connectAttr "MaterialArchFanFold2.o" "MaterialArchFanFold.i1[2]";
connectAttr "MaterialArchFanBreadth.ocr" "MaterialArchFanFold0.i1";
connectAttr "MaterialArchFanColourCloud.ocr" "MaterialArchFanFold1.i1";
connectAttr "MaterialArchFanVelour.ocr" "MaterialArchFanFold2.i1";
connectAttr "MaterialArchFanIrregularPatchX0.o" "MaterialArchFanIrregularPatchX.i1[0]"
		;
connectAttr "MaterialArchFanIrregularPatchX1.o" "MaterialArchFanIrregularPatchX.i1[1]"
		;
connectAttr "MaterialArchFanFold.o1" "MaterialArchFanIrregularPatchX0.i1";
connectAttr "MaterialArchFanLength.ocr" "MaterialArchFanIrregularPatchX1.i1";
connectAttr "MaterialArchFanIrregularPatchY0.o" "MaterialArchFanIrregularPatchY.i1[0]"
		;
connectAttr "MaterialArchFanIrregularPatchY1.o" "MaterialArchFanIrregularPatchY.i1[1]"
		;
connectAttr "MaterialArchFanFold.o1" "MaterialArchFanIrregularPatchY0.i1";
connectAttr "MaterialArchFanLength.ocr" "MaterialArchFanIrregularPatchY1.i1";
connectAttr "MaterialArchFanIrregularPatchX.o1" "MaterialArchFanIrregularPatchUU.i1"
		;
connectAttr "MaterialArchFanIrregularPatchX.o1" "MaterialArchFanIrregularPatchUU.i2"
		;
connectAttr "MaterialArchFanIrregularPatchY.o1" "MaterialArchFanIrregularPatchVV.i1"
		;
connectAttr "MaterialArchFanIrregularPatchY.o1" "MaterialArchFanIrregularPatchVV.i2"
		;
connectAttr "MaterialArchFanIrregularPatchRadius0.o" "MaterialArchFanIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialArchFanIrregularPatchRadius1.o" "MaterialArchFanIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialArchFanIrregularPatchUU.o" "MaterialArchFanIrregularPatchRadius0.i1"
		;
connectAttr "MaterialArchFanIrregularPatchVV.o" "MaterialArchFanIrregularPatchRadius1.i1"
		;
connectAttr "MaterialArchFanFeather0.o" "MaterialArchFanFeather.i1[0]";
connectAttr "MaterialArchFanFeather1.o" "MaterialArchFanFeather.i1[1]";
connectAttr "MaterialArchFanFeather2.o" "MaterialArchFanFeather.i1[2]";
connectAttr "MaterialArchFanFeather3.o" "MaterialArchFanFeather.i1[3]";
connectAttr "MaterialArchFanIrregularPatchRadius.o1" "MaterialArchFanFeather0.i1"
		;
connectAttr "MaterialArchFanVelour.ocr" "MaterialArchFanFeather1.i1";
connectAttr "MaterialArchFanColourCloud.ocr" "MaterialArchFanFeather2.i1";
connectAttr "MaterialArchFanFinalTooth.ocr" "MaterialArchFanFeather3.i1";
connectAttr "MaterialArchFanFuzzMatrix.o" "MaterialArchFanFuzz.uv";
connectAttr "MaterialArchFanFuzzMatrix.ofs" "MaterialArchFanFuzz.fs";
connectAttr "MaterialArchFanStem0.o" "MaterialArchFanStem.i1[0]";
connectAttr "MaterialArchFanFold.o1" "MaterialArchFanStem0.i1";
connectAttr "MaterialArchFanStem.o1" "MaterialArchFanLongFork.i1";
connectAttr "MaterialArchFanLength.ocr" "MaterialArchFanLongFork.i2";
connectAttr "MaterialArchFanWanderMatrix.o" "MaterialArchFanWander.uv";
connectAttr "MaterialArchFanWanderMatrix.ofs" "MaterialArchFanWander.fs";
connectAttr "MaterialArchFanCordAxis0.o" "MaterialArchFanCordAxis.i1[0]";
connectAttr "MaterialArchFanCordAxis1.o" "MaterialArchFanCordAxis.i1[1]";
connectAttr "MaterialArchFanCordAxis2.o" "MaterialArchFanCordAxis.i1[2]";
connectAttr "MaterialArchFanStem.o1" "MaterialArchFanCordAxis0.i1";
connectAttr "MaterialArchFanLongFork.o" "MaterialArchFanCordAxis1.i1";
connectAttr "MaterialArchFanWander.ocr" "MaterialArchFanCordAxis2.i1";
connectAttr "MaterialArchFanCordAxis.o1" "MaterialArchFanThickCordsLimit.ipr";
connectAttr "MaterialArchFanThickCordsLimit.opr" "MaterialArchFanThickCords.v";
connectAttr "MaterialArchFanSideForks0.o" "MaterialArchFanSideForks.i1[0]";
connectAttr "MaterialArchFanSideForks1.o" "MaterialArchFanSideForks.i1[1]";
connectAttr "MaterialArchFanSideForks2.o" "MaterialArchFanSideForks.i1[2]";
connectAttr "MaterialArchFanCordAxis.o1" "MaterialArchFanSideForks0.i1";
connectAttr "MaterialArchFanLength.ocr" "MaterialArchFanSideForks1.i1";
connectAttr "MaterialArchFanColourCloud.ocr" "MaterialArchFanSideForks2.i1";
connectAttr "MaterialArchFanSideForks.o1" "MaterialArchFanFineCordsLimit.ipr";
connectAttr "MaterialArchFanFineCordsLimit.opr" "MaterialArchFanFineCords.v";
connectAttr "MaterialArchFanFineCords.ocr" "MaterialArchFanThreadlets.i1";
connectAttr "MaterialArchFanColourCloud.ocr" "MaterialArchFanThreadlets.i2";
connectAttr "MaterialArchFanDowny0.o" "MaterialArchFanDowny.i1[0]";
connectAttr "MaterialArchFanDowny1.o" "MaterialArchFanDowny.i1[1]";
connectAttr "MaterialArchFanDowny2.o" "MaterialArchFanDowny.i1[2]";
connectAttr "MaterialArchFanDowny3.o" "MaterialArchFanDowny.i1[3]";
connectAttr "MaterialArchFanDowny4.o" "MaterialArchFanDowny.i1[4]";
connectAttr "MaterialArchFanThreadlets.o" "MaterialArchFanDowny0.i1";
connectAttr "MaterialArchFanThickCords.ocr" "MaterialArchFanDowny1.i1";
connectAttr "MaterialArchFanFuzz.ocr" "MaterialArchFanDowny2.i1";
connectAttr "MaterialArchFanWander.ocr" "MaterialArchFanDowny3.i1";
connectAttr "MaterialArchFanVelour.ocr" "MaterialArchFanDowny4.i1";
connectAttr "MaterialArchFanDowny.o1" "MaterialArchFanLimited.i1";
connectAttr "MaterialArchFanFeather.o1" "MaterialArchFanLimited.i2";
connectAttr "MaterialArchFanLimited.o" "MaterialArchFanOccupiedLimit.ipr";
connectAttr "MaterialArchFanOccupiedLimit.opr" "MaterialArchFanOccupied.v";
connectAttr "MaterialArchFanPaleThreads0.o" "MaterialArchFanPaleThreads.i1[0]";
connectAttr "MaterialArchFanPaleThreads1.o" "MaterialArchFanPaleThreads.i1[1]";
connectAttr "MaterialArchFanPaleThreads2.o" "MaterialArchFanPaleThreads.i1[2]";
connectAttr "MaterialArchFanPaleThreads3.o" "MaterialArchFanPaleThreads.i1[3]";
connectAttr "MaterialArchFanColourCloud.ocr" "MaterialArchFanPaleThreads0.i1";
connectAttr "MaterialArchFanFuzz.ocr" "MaterialArchFanPaleThreads1.i1";
connectAttr "MaterialArchFanThickCords.ocr" "MaterialArchFanPaleThreads2.i1";
connectAttr "MaterialArchFanThreadlets.o" "MaterialArchFanPaleThreads3.i1";
connectAttr "MaterialArchFanLifting0.o" "MaterialArchFanLifting.i1[0]";
connectAttr "MaterialArchFanLifting1.o" "MaterialArchFanLifting.i1[1]";
connectAttr "MaterialArchFanLifting2.o" "MaterialArchFanLifting.i1[2]";
connectAttr "MaterialArchFanLifting3.o" "MaterialArchFanLifting.i1[3]";
connectAttr "MaterialArchFanColourCloud.ocr" "MaterialArchFanLifting0.i1";
connectAttr "MaterialArchFanThickCords.ocr" "MaterialArchFanLifting1.i1";
connectAttr "MaterialArchFanThreadlets.o" "MaterialArchFanLifting2.i1";
connectAttr "MaterialArchFanFuzz.ocr" "MaterialArchFanLifting3.i1";
connectAttr "MaterialArchFanFibreWidth0.o" "MaterialArchFanFibreWidth.i1[0]";
connectAttr "MaterialArchFanFibreWidth1.o" "MaterialArchFanFibreWidth.i1[1]";
connectAttr "MaterialArchFanFinalTooth.ocr" "MaterialArchFanFibreWidth0.i1";
connectAttr "MaterialArchFanThickCords.ocr" "MaterialArchFanFibreWidth1.i1";
connectAttr "MaterialArchFanPaleThreads.o1" "MaterialArchFanColourInputLimit.ipr"
		;
connectAttr "MaterialArchFanLifting.o1" "MaterialArchFanReliefInputLimit.ipr";
connectAttr "MaterialArchFanFibreWidth.o1" "MaterialArchFanFinishInputLimit.ipr"
		;
connectAttr "MaterialArchFanColourInputLimit.opr" "MaterialArchFanBody.v";
connectAttr "MaterialArchFanFinishInputLimit.opr" "MaterialArchFanFinish.v";
connectAttr "MaterialArchFanReliefInputLimit.opr" "MaterialArchFanFieldSection.v"
		;
connectAttr "MaterialArchFanBody.oc" "MaterialArchFan.base_color";
connectAttr "MaterialArchFanFinish.ocr" "MaterialArchFan.specular_roughness";
connectAttr "MaterialArchFanImpression.o" "MaterialArchFan.n";
connectAttr "MaterialArchFanBody.oc" "MaterialArchFan.subsurface_color";
connectAttr "MaterialArchFanOccupied.oc" "MaterialArchFan.opacity";
connectAttr "MaterialArchFanFieldSection.ocr" "MaterialArchFanImpression.bv";
connectAttr "MaterialArchFan.out" "MaterialArchFanCasting.ss";
connectAttr "MaterialArchFanCouponShape.iog" "MaterialArchFanCasting.dsm" -na;
connectAttr "MaterialArchFanCasting.msg" "materialInfo3.sg";
connectAttr "polyCube3.out" "polyBevel3.ip";
connectAttr "MaterialArchFanCouponShape.wm" "polyBevel3.mp";
connectAttr "MaterialArchFanFieldSection.ocr" "MaterialArchFanRead.i1x";
connectAttr "MaterialArchFanFinish.ocr" "MaterialArchFanRead.i1y";
connectAttr "MaterialArchFanOccupied.ocr" "MaterialArchFanRead.i1z";
connectAttr "MaterialBehindSkirtingBreadthFrame.o" "MaterialBehindSkirtingBreadth.uv"
		;
connectAttr "MaterialBehindSkirtingBreadthFrame.ofs" "MaterialBehindSkirtingBreadth.fs"
		;
connectAttr "MaterialBehindSkirtingLengthFrame.o" "MaterialBehindSkirtingLength.uv"
		;
connectAttr "MaterialBehindSkirtingLengthFrame.ofs" "MaterialBehindSkirtingLength.fs"
		;
connectAttr "MaterialBehindSkirtingColourCloudMatrix.o" "MaterialBehindSkirtingColourCloud.uv"
		;
connectAttr "MaterialBehindSkirtingColourCloudMatrix.ofs" "MaterialBehindSkirtingColourCloud.fs"
		;
connectAttr "MaterialBehindSkirtingVelourMatrix.o" "MaterialBehindSkirtingVelour.uv"
		;
connectAttr "MaterialBehindSkirtingVelourMatrix.ofs" "MaterialBehindSkirtingVelour.fs"
		;
connectAttr "MaterialBehindSkirtingFinalToothMatrix.o" "MaterialBehindSkirtingFinalTooth.uv"
		;
connectAttr "MaterialBehindSkirtingFinalToothMatrix.ofs" "MaterialBehindSkirtingFinalTooth.fs"
		;
connectAttr "MaterialBehindSkirtingFold0.o" "MaterialBehindSkirtingFold.i1[0]";
connectAttr "MaterialBehindSkirtingFold1.o" "MaterialBehindSkirtingFold.i1[1]";
connectAttr "MaterialBehindSkirtingFold2.o" "MaterialBehindSkirtingFold.i1[2]";
connectAttr "MaterialBehindSkirtingBreadth.ocr" "MaterialBehindSkirtingFold0.i1"
		;
connectAttr "MaterialBehindSkirtingColourCloud.ocr" "MaterialBehindSkirtingFold1.i1"
		;
connectAttr "MaterialBehindSkirtingVelour.ocr" "MaterialBehindSkirtingFold2.i1";
connectAttr "MaterialBehindSkirtingIrregularPatchX0.o" "MaterialBehindSkirtingIrregularPatchX.i1[0]"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchX1.o" "MaterialBehindSkirtingIrregularPatchX.i1[1]"
		;
connectAttr "MaterialBehindSkirtingFold.o1" "MaterialBehindSkirtingIrregularPatchX0.i1"
		;
connectAttr "MaterialBehindSkirtingLength.ocr" "MaterialBehindSkirtingIrregularPatchX1.i1"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchY0.o" "MaterialBehindSkirtingIrregularPatchY.i1[0]"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchY1.o" "MaterialBehindSkirtingIrregularPatchY.i1[1]"
		;
connectAttr "MaterialBehindSkirtingFold.o1" "MaterialBehindSkirtingIrregularPatchY0.i1"
		;
connectAttr "MaterialBehindSkirtingLength.ocr" "MaterialBehindSkirtingIrregularPatchY1.i1"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchX.o1" "MaterialBehindSkirtingIrregularPatchUU.i1"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchX.o1" "MaterialBehindSkirtingIrregularPatchUU.i2"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchY.o1" "MaterialBehindSkirtingIrregularPatchVV.i1"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchY.o1" "MaterialBehindSkirtingIrregularPatchVV.i2"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchRadius0.o" "MaterialBehindSkirtingIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchRadius1.o" "MaterialBehindSkirtingIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchUU.o" "MaterialBehindSkirtingIrregularPatchRadius0.i1"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchVV.o" "MaterialBehindSkirtingIrregularPatchRadius1.i1"
		;
connectAttr "MaterialBehindSkirtingFeather0.o" "MaterialBehindSkirtingFeather.i1[0]"
		;
connectAttr "MaterialBehindSkirtingFeather1.o" "MaterialBehindSkirtingFeather.i1[1]"
		;
connectAttr "MaterialBehindSkirtingFeather2.o" "MaterialBehindSkirtingFeather.i1[2]"
		;
connectAttr "MaterialBehindSkirtingFeather3.o" "MaterialBehindSkirtingFeather.i1[3]"
		;
connectAttr "MaterialBehindSkirtingIrregularPatchRadius.o1" "MaterialBehindSkirtingFeather0.i1"
		;
connectAttr "MaterialBehindSkirtingVelour.ocr" "MaterialBehindSkirtingFeather1.i1"
		;
connectAttr "MaterialBehindSkirtingColourCloud.ocr" "MaterialBehindSkirtingFeather2.i1"
		;
connectAttr "MaterialBehindSkirtingFinalTooth.ocr" "MaterialBehindSkirtingFeather3.i1"
		;
connectAttr "MaterialBehindSkirtingFuzzMatrix.o" "MaterialBehindSkirtingFuzz.uv"
		;
connectAttr "MaterialBehindSkirtingFuzzMatrix.ofs" "MaterialBehindSkirtingFuzz.fs"
		;
connectAttr "MaterialBehindSkirtingStem0.o" "MaterialBehindSkirtingStem.i1[0]";
connectAttr "MaterialBehindSkirtingFold.o1" "MaterialBehindSkirtingStem0.i1";
connectAttr "MaterialBehindSkirtingStem.o1" "MaterialBehindSkirtingLongFork.i1";
connectAttr "MaterialBehindSkirtingLength.ocr" "MaterialBehindSkirtingLongFork.i2"
		;
connectAttr "MaterialBehindSkirtingWanderMatrix.o" "MaterialBehindSkirtingWander.uv"
		;
connectAttr "MaterialBehindSkirtingWanderMatrix.ofs" "MaterialBehindSkirtingWander.fs"
		;
connectAttr "MaterialBehindSkirtingCordAxis0.o" "MaterialBehindSkirtingCordAxis.i1[0]"
		;
connectAttr "MaterialBehindSkirtingCordAxis1.o" "MaterialBehindSkirtingCordAxis.i1[1]"
		;
connectAttr "MaterialBehindSkirtingCordAxis2.o" "MaterialBehindSkirtingCordAxis.i1[2]"
		;
connectAttr "MaterialBehindSkirtingStem.o1" "MaterialBehindSkirtingCordAxis0.i1"
		;
connectAttr "MaterialBehindSkirtingLongFork.o" "MaterialBehindSkirtingCordAxis1.i1"
		;
connectAttr "MaterialBehindSkirtingWander.ocr" "MaterialBehindSkirtingCordAxis2.i1"
		;
connectAttr "MaterialBehindSkirtingCordAxis.o1" "MaterialBehindSkirtingThickCordsLimit.ipr"
		;
connectAttr "MaterialBehindSkirtingThickCordsLimit.opr" "MaterialBehindSkirtingThickCords.v"
		;
connectAttr "MaterialBehindSkirtingSideForks0.o" "MaterialBehindSkirtingSideForks.i1[0]"
		;
connectAttr "MaterialBehindSkirtingSideForks1.o" "MaterialBehindSkirtingSideForks.i1[1]"
		;
connectAttr "MaterialBehindSkirtingSideForks2.o" "MaterialBehindSkirtingSideForks.i1[2]"
		;
connectAttr "MaterialBehindSkirtingCordAxis.o1" "MaterialBehindSkirtingSideForks0.i1"
		;
connectAttr "MaterialBehindSkirtingLength.ocr" "MaterialBehindSkirtingSideForks1.i1"
		;
connectAttr "MaterialBehindSkirtingColourCloud.ocr" "MaterialBehindSkirtingSideForks2.i1"
		;
connectAttr "MaterialBehindSkirtingSideForks.o1" "MaterialBehindSkirtingFineCordsLimit.ipr"
		;
connectAttr "MaterialBehindSkirtingFineCordsLimit.opr" "MaterialBehindSkirtingFineCords.v"
		;
connectAttr "MaterialBehindSkirtingFineCords.ocr" "MaterialBehindSkirtingThreadlets.i1"
		;
connectAttr "MaterialBehindSkirtingColourCloud.ocr" "MaterialBehindSkirtingThreadlets.i2"
		;
connectAttr "MaterialBehindSkirtingDowny0.o" "MaterialBehindSkirtingDowny.i1[0]"
		;
connectAttr "MaterialBehindSkirtingDowny1.o" "MaterialBehindSkirtingDowny.i1[1]"
		;
connectAttr "MaterialBehindSkirtingDowny2.o" "MaterialBehindSkirtingDowny.i1[2]"
		;
connectAttr "MaterialBehindSkirtingDowny3.o" "MaterialBehindSkirtingDowny.i1[3]"
		;
connectAttr "MaterialBehindSkirtingDowny4.o" "MaterialBehindSkirtingDowny.i1[4]"
		;
connectAttr "MaterialBehindSkirtingThreadlets.o" "MaterialBehindSkirtingDowny0.i1"
		;
connectAttr "MaterialBehindSkirtingThickCords.ocr" "MaterialBehindSkirtingDowny1.i1"
		;
connectAttr "MaterialBehindSkirtingFuzz.ocr" "MaterialBehindSkirtingDowny2.i1";
connectAttr "MaterialBehindSkirtingWander.ocr" "MaterialBehindSkirtingDowny3.i1"
		;
connectAttr "MaterialBehindSkirtingVelour.ocr" "MaterialBehindSkirtingDowny4.i1"
		;
connectAttr "MaterialBehindSkirtingDowny.o1" "MaterialBehindSkirtingLimited.i1";
connectAttr "MaterialBehindSkirtingFeather.o1" "MaterialBehindSkirtingLimited.i2"
		;
connectAttr "MaterialBehindSkirtingLimited.o" "MaterialBehindSkirtingOccupiedLimit.ipr"
		;
connectAttr "MaterialBehindSkirtingOccupiedLimit.opr" "MaterialBehindSkirtingOccupied.v"
		;
connectAttr "MaterialBehindSkirtingPaleThreads0.o" "MaterialBehindSkirtingPaleThreads.i1[0]"
		;
connectAttr "MaterialBehindSkirtingPaleThreads1.o" "MaterialBehindSkirtingPaleThreads.i1[1]"
		;
connectAttr "MaterialBehindSkirtingPaleThreads2.o" "MaterialBehindSkirtingPaleThreads.i1[2]"
		;
connectAttr "MaterialBehindSkirtingPaleThreads3.o" "MaterialBehindSkirtingPaleThreads.i1[3]"
		;
connectAttr "MaterialBehindSkirtingColourCloud.ocr" "MaterialBehindSkirtingPaleThreads0.i1"
		;
connectAttr "MaterialBehindSkirtingFuzz.ocr" "MaterialBehindSkirtingPaleThreads1.i1"
		;
connectAttr "MaterialBehindSkirtingThickCords.ocr" "MaterialBehindSkirtingPaleThreads2.i1"
		;
connectAttr "MaterialBehindSkirtingThreadlets.o" "MaterialBehindSkirtingPaleThreads3.i1"
		;
connectAttr "MaterialBehindSkirtingLifting0.o" "MaterialBehindSkirtingLifting.i1[0]"
		;
connectAttr "MaterialBehindSkirtingLifting1.o" "MaterialBehindSkirtingLifting.i1[1]"
		;
connectAttr "MaterialBehindSkirtingLifting2.o" "MaterialBehindSkirtingLifting.i1[2]"
		;
connectAttr "MaterialBehindSkirtingLifting3.o" "MaterialBehindSkirtingLifting.i1[3]"
		;
connectAttr "MaterialBehindSkirtingColourCloud.ocr" "MaterialBehindSkirtingLifting0.i1"
		;
connectAttr "MaterialBehindSkirtingThickCords.ocr" "MaterialBehindSkirtingLifting1.i1"
		;
connectAttr "MaterialBehindSkirtingThreadlets.o" "MaterialBehindSkirtingLifting2.i1"
		;
connectAttr "MaterialBehindSkirtingFuzz.ocr" "MaterialBehindSkirtingLifting3.i1"
		;
connectAttr "MaterialBehindSkirtingFibreWidth0.o" "MaterialBehindSkirtingFibreWidth.i1[0]"
		;
connectAttr "MaterialBehindSkirtingFibreWidth1.o" "MaterialBehindSkirtingFibreWidth.i1[1]"
		;
connectAttr "MaterialBehindSkirtingFinalTooth.ocr" "MaterialBehindSkirtingFibreWidth0.i1"
		;
connectAttr "MaterialBehindSkirtingThickCords.ocr" "MaterialBehindSkirtingFibreWidth1.i1"
		;
connectAttr "MaterialBehindSkirtingPaleThreads.o1" "MaterialBehindSkirtingColourInputLimit.ipr"
		;
connectAttr "MaterialBehindSkirtingLifting.o1" "MaterialBehindSkirtingReliefInputLimit.ipr"
		;
connectAttr "MaterialBehindSkirtingFibreWidth.o1" "MaterialBehindSkirtingFinishInputLimit.ipr"
		;
connectAttr "MaterialBehindSkirtingColourInputLimit.opr" "MaterialBehindSkirtingBody.v"
		;
connectAttr "MaterialBehindSkirtingFinishInputLimit.opr" "MaterialBehindSkirtingFinish.v"
		;
connectAttr "MaterialBehindSkirtingReliefInputLimit.opr" "MaterialBehindSkirtingFieldSection.v"
		;
connectAttr "MaterialBehindSkirtingBody.oc" "MaterialBehindSkirting.base_color";
connectAttr "MaterialBehindSkirtingFinish.ocr" "MaterialBehindSkirting.specular_roughness"
		;
connectAttr "MaterialBehindSkirtingImpression.o" "MaterialBehindSkirting.n";
connectAttr "MaterialBehindSkirtingBody.oc" "MaterialBehindSkirting.subsurface_color"
		;
connectAttr "MaterialBehindSkirtingOccupied.oc" "MaterialBehindSkirting.opacity"
		;
connectAttr "MaterialBehindSkirtingFieldSection.ocr" "MaterialBehindSkirtingImpression.bv"
		;
connectAttr "MaterialBehindSkirting.out" "MaterialBehindSkirtingCasting.ss";
connectAttr "MaterialBehindSkirtingCouponShape.iog" "MaterialBehindSkirtingCasting.dsm"
		 -na;
connectAttr "MaterialBehindSkirtingCasting.msg" "materialInfo4.sg";
connectAttr "polyCube4.out" "polyBevel4.ip";
connectAttr "MaterialBehindSkirtingCouponShape.wm" "polyBevel4.mp";
connectAttr "MaterialBehindSkirtingFieldSection.ocr" "MaterialBehindSkirtingRead.i1x"
		;
connectAttr "MaterialBehindSkirtingFinish.ocr" "MaterialBehindSkirtingRead.i1y";
connectAttr "MaterialBehindSkirtingOccupied.ocr" "MaterialBehindSkirtingRead.i1z"
		;
connectAttr "MaterialRustPlateBreadthFrame.o" "MaterialRustPlateBreadth.uv";
connectAttr "MaterialRustPlateBreadthFrame.ofs" "MaterialRustPlateBreadth.fs";
connectAttr "MaterialRustPlateLengthFrame.o" "MaterialRustPlateLength.uv";
connectAttr "MaterialRustPlateLengthFrame.ofs" "MaterialRustPlateLength.fs";
connectAttr "MaterialRustPlateColourCloudMatrix.o" "MaterialRustPlateColourCloud.uv"
		;
connectAttr "MaterialRustPlateColourCloudMatrix.ofs" "MaterialRustPlateColourCloud.fs"
		;
connectAttr "MaterialRustPlateVelourMatrix.o" "MaterialRustPlateVelour.uv";
connectAttr "MaterialRustPlateVelourMatrix.ofs" "MaterialRustPlateVelour.fs";
connectAttr "MaterialRustPlateFinalToothMatrix.o" "MaterialRustPlateFinalTooth.uv"
		;
connectAttr "MaterialRustPlateFinalToothMatrix.ofs" "MaterialRustPlateFinalTooth.fs"
		;
connectAttr "MaterialRustPlateFold0.o" "MaterialRustPlateFold.i1[0]";
connectAttr "MaterialRustPlateFold1.o" "MaterialRustPlateFold.i1[1]";
connectAttr "MaterialRustPlateFold2.o" "MaterialRustPlateFold.i1[2]";
connectAttr "MaterialRustPlateBreadth.ocr" "MaterialRustPlateFold0.i1";
connectAttr "MaterialRustPlateColourCloud.ocr" "MaterialRustPlateFold1.i1";
connectAttr "MaterialRustPlateVelour.ocr" "MaterialRustPlateFold2.i1";
connectAttr "MaterialRustPlateIrregularPatchX0.o" "MaterialRustPlateIrregularPatchX.i1[0]"
		;
connectAttr "MaterialRustPlateIrregularPatchX1.o" "MaterialRustPlateIrregularPatchX.i1[1]"
		;
connectAttr "MaterialRustPlateFold.o1" "MaterialRustPlateIrregularPatchX0.i1";
connectAttr "MaterialRustPlateLength.ocr" "MaterialRustPlateIrregularPatchX1.i1"
		;
connectAttr "MaterialRustPlateIrregularPatchY0.o" "MaterialRustPlateIrregularPatchY.i1[0]"
		;
connectAttr "MaterialRustPlateIrregularPatchY1.o" "MaterialRustPlateIrregularPatchY.i1[1]"
		;
connectAttr "MaterialRustPlateFold.o1" "MaterialRustPlateIrregularPatchY0.i1";
connectAttr "MaterialRustPlateLength.ocr" "MaterialRustPlateIrregularPatchY1.i1"
		;
connectAttr "MaterialRustPlateIrregularPatchX.o1" "MaterialRustPlateIrregularPatchUU.i1"
		;
connectAttr "MaterialRustPlateIrregularPatchX.o1" "MaterialRustPlateIrregularPatchUU.i2"
		;
connectAttr "MaterialRustPlateIrregularPatchY.o1" "MaterialRustPlateIrregularPatchVV.i1"
		;
connectAttr "MaterialRustPlateIrregularPatchY.o1" "MaterialRustPlateIrregularPatchVV.i2"
		;
connectAttr "MaterialRustPlateIrregularPatchRadius0.o" "MaterialRustPlateIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialRustPlateIrregularPatchRadius1.o" "MaterialRustPlateIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialRustPlateIrregularPatchUU.o" "MaterialRustPlateIrregularPatchRadius0.i1"
		;
connectAttr "MaterialRustPlateIrregularPatchVV.o" "MaterialRustPlateIrregularPatchRadius1.i1"
		;
connectAttr "MaterialRustPlateFeather0.o" "MaterialRustPlateFeather.i1[0]";
connectAttr "MaterialRustPlateFeather1.o" "MaterialRustPlateFeather.i1[1]";
connectAttr "MaterialRustPlateFeather2.o" "MaterialRustPlateFeather.i1[2]";
connectAttr "MaterialRustPlateFeather3.o" "MaterialRustPlateFeather.i1[3]";
connectAttr "MaterialRustPlateIrregularPatchRadius.o1" "MaterialRustPlateFeather0.i1"
		;
connectAttr "MaterialRustPlateVelour.ocr" "MaterialRustPlateFeather1.i1";
connectAttr "MaterialRustPlateColourCloud.ocr" "MaterialRustPlateFeather2.i1";
connectAttr "MaterialRustPlateFinalTooth.ocr" "MaterialRustPlateFeather3.i1";
connectAttr "MaterialRustPlateFuzzMatrix.o" "MaterialRustPlateFuzz.uv";
connectAttr "MaterialRustPlateFuzzMatrix.ofs" "MaterialRustPlateFuzz.fs";
connectAttr "MaterialRustPlateFleshEdge0.o" "MaterialRustPlateFleshEdge.i1[0]";
connectAttr "MaterialRustPlateFleshEdge1.o" "MaterialRustPlateFleshEdge.i1[1]";
connectAttr "MaterialRustPlateFleshEdge2.o" "MaterialRustPlateFleshEdge.i1[2]";
connectAttr "MaterialRustPlateIrregularPatchRadius.o1" "MaterialRustPlateFleshEdge0.i1"
		;
connectAttr "MaterialRustPlateVelour.ocr" "MaterialRustPlateFleshEdge1.i1";
connectAttr "MaterialRustPlateColourCloud.ocr" "MaterialRustPlateFleshEdge2.i1";
connectAttr "MaterialRustPlateFleshEdge.o1" "MaterialRustPlateFoldedLimit.ipr";
connectAttr "MaterialRustPlateFoldedLimit.opr" "MaterialRustPlateFolded.v";
connectAttr "MaterialRustPlateFold.o1" "MaterialRustPlateChannelsLimit.ipr";
connectAttr "MaterialRustPlateChannelsLimit.opr" "MaterialRustPlateChannels.v";
connectAttr "MaterialRustPlateFruitCrustHalf0.o" "MaterialRustPlateFruitCrustHalf.i1[0]"
		;
connectAttr "MaterialRustPlateFleshEdge.o1" "MaterialRustPlateFruitCrustHalf0.i1"
		;
connectAttr "MaterialRustPlateFruitCrustHalf.o1" "MaterialRustPlateFruitCrustLimit.ipr"
		;
connectAttr "MaterialRustPlateFruitCrustLimit.opr" "MaterialRustPlateFruitCrust.v"
		;
connectAttr "MaterialRustPlateFruitCrust.ocr" "MaterialRustPlateOccupiedLimit.ipr"
		;
connectAttr "MaterialRustPlateOccupiedLimit.opr" "MaterialRustPlateOccupied.v";
connectAttr "MaterialRustPlateFleshEdge.o1" "MaterialRustPlatePaleSpillLimit.ipr"
		;
connectAttr "MaterialRustPlatePaleSpillLimit.opr" "MaterialRustPlatePaleSpill.v"
		;
connectAttr "MaterialRustPlateRustPlate0.o" "MaterialRustPlateRustPlate.i1[0]";
connectAttr "MaterialRustPlateRustPlate1.o" "MaterialRustPlateRustPlate.i1[1]";
connectAttr "MaterialRustPlateRustPlate2.o" "MaterialRustPlateRustPlate.i1[2]";
connectAttr "MaterialRustPlateRustPlate3.o" "MaterialRustPlateRustPlate.i1[3]";
connectAttr "MaterialRustPlatePaleSpill.ocr" "MaterialRustPlateRustPlate0.i1";
connectAttr "MaterialRustPlateColourCloud.ocr" "MaterialRustPlateRustPlate1.i1";
connectAttr "MaterialRustPlateChannels.ocr" "MaterialRustPlateRustPlate2.i1";
connectAttr "MaterialRustPlateFinalTooth.ocr" "MaterialRustPlateRustPlate3.i1";
connectAttr "MaterialRustPlateThickPlate0.o" "MaterialRustPlateThickPlate.i1[0]"
		;
connectAttr "MaterialRustPlateThickPlate1.o" "MaterialRustPlateThickPlate.i1[1]"
		;
connectAttr "MaterialRustPlateThickPlate2.o" "MaterialRustPlateThickPlate.i1[2]"
		;
connectAttr "MaterialRustPlateFolded.ocr" "MaterialRustPlateThickPlate0.i1";
connectAttr "MaterialRustPlateChannels.ocr" "MaterialRustPlateThickPlate1.i1";
connectAttr "MaterialRustPlateFuzz.ocr" "MaterialRustPlateThickPlate2.i1";
connectAttr "MaterialRustPlateOrangeDust0.o" "MaterialRustPlateOrangeDust.i1[0]"
		;
connectAttr "MaterialRustPlateOrangeDust1.o" "MaterialRustPlateOrangeDust.i1[1]"
		;
connectAttr "MaterialRustPlateColourCloud.ocr" "MaterialRustPlateOrangeDust0.i1"
		;
connectAttr "MaterialRustPlateVelour.ocr" "MaterialRustPlateOrangeDust1.i1";
connectAttr "MaterialRustPlateRustPlate.o1" "MaterialRustPlateColourInputLimit.ipr"
		;
connectAttr "MaterialRustPlateThickPlate.o1" "MaterialRustPlateReliefInputLimit.ipr"
		;
connectAttr "MaterialRustPlateOrangeDust.o1" "MaterialRustPlateFinishInputLimit.ipr"
		;
connectAttr "MaterialRustPlateColourInputLimit.opr" "MaterialRustPlateBody.v";
connectAttr "MaterialRustPlateFinishInputLimit.opr" "MaterialRustPlateFinish.v";
connectAttr "MaterialRustPlateReliefInputLimit.opr" "MaterialRustPlateFieldSection.v"
		;
connectAttr "MaterialRustPlateBody.oc" "MaterialRustPlate.base_color";
connectAttr "MaterialRustPlateFinish.ocr" "MaterialRustPlate.specular_roughness"
		;
connectAttr "MaterialRustPlateImpression.o" "MaterialRustPlate.n";
connectAttr "MaterialRustPlateBody.oc" "MaterialRustPlate.subsurface_color";
connectAttr "MaterialRustPlateOccupied.oc" "MaterialRustPlate.opacity";
connectAttr "MaterialRustPlateFieldSection.ocr" "MaterialRustPlateImpression.bv"
		;
connectAttr "MaterialRustPlate.out" "MaterialRustPlateCasting.ss";
connectAttr "MaterialRustPlateCouponShape.iog" "MaterialRustPlateCasting.dsm" -na
		;
connectAttr "MaterialRustPlateCasting.msg" "materialInfo5.sg";
connectAttr "polyCube5.out" "polyBevel5.ip";
connectAttr "MaterialRustPlateCouponShape.wm" "polyBevel5.mp";
connectAttr "MaterialRustPlateFieldSection.ocr" "MaterialRustPlateRead.i1x";
connectAttr "MaterialRustPlateFinish.ocr" "MaterialRustPlateRead.i1y";
connectAttr "MaterialRustPlateOccupied.ocr" "MaterialRustPlateRead.i1z";
connectAttr "MaterialLedgerMouldBreadthFrame.o" "MaterialLedgerMouldBreadth.uv";
connectAttr "MaterialLedgerMouldBreadthFrame.ofs" "MaterialLedgerMouldBreadth.fs"
		;
connectAttr "MaterialLedgerMouldLengthFrame.o" "MaterialLedgerMouldLength.uv";
connectAttr "MaterialLedgerMouldLengthFrame.ofs" "MaterialLedgerMouldLength.fs";
connectAttr "MaterialLedgerMouldColourCloudMatrix.o" "MaterialLedgerMouldColourCloud.uv"
		;
connectAttr "MaterialLedgerMouldColourCloudMatrix.ofs" "MaterialLedgerMouldColourCloud.fs"
		;
connectAttr "MaterialLedgerMouldVelourMatrix.o" "MaterialLedgerMouldVelour.uv";
connectAttr "MaterialLedgerMouldVelourMatrix.ofs" "MaterialLedgerMouldVelour.fs"
		;
connectAttr "MaterialLedgerMouldFinalToothMatrix.o" "MaterialLedgerMouldFinalTooth.uv"
		;
connectAttr "MaterialLedgerMouldFinalToothMatrix.ofs" "MaterialLedgerMouldFinalTooth.fs"
		;
connectAttr "MaterialLedgerMouldFold0.o" "MaterialLedgerMouldFold.i1[0]";
connectAttr "MaterialLedgerMouldFold1.o" "MaterialLedgerMouldFold.i1[1]";
connectAttr "MaterialLedgerMouldFold2.o" "MaterialLedgerMouldFold.i1[2]";
connectAttr "MaterialLedgerMouldBreadth.ocr" "MaterialLedgerMouldFold0.i1";
connectAttr "MaterialLedgerMouldColourCloud.ocr" "MaterialLedgerMouldFold1.i1";
connectAttr "MaterialLedgerMouldVelour.ocr" "MaterialLedgerMouldFold2.i1";
connectAttr "MaterialLedgerMouldIrregularPatchX0.o" "MaterialLedgerMouldIrregularPatchX.i1[0]"
		;
connectAttr "MaterialLedgerMouldIrregularPatchX1.o" "MaterialLedgerMouldIrregularPatchX.i1[1]"
		;
connectAttr "MaterialLedgerMouldFold.o1" "MaterialLedgerMouldIrregularPatchX0.i1"
		;
connectAttr "MaterialLedgerMouldLength.ocr" "MaterialLedgerMouldIrregularPatchX1.i1"
		;
connectAttr "MaterialLedgerMouldIrregularPatchY0.o" "MaterialLedgerMouldIrregularPatchY.i1[0]"
		;
connectAttr "MaterialLedgerMouldIrregularPatchY1.o" "MaterialLedgerMouldIrregularPatchY.i1[1]"
		;
connectAttr "MaterialLedgerMouldFold.o1" "MaterialLedgerMouldIrregularPatchY0.i1"
		;
connectAttr "MaterialLedgerMouldLength.ocr" "MaterialLedgerMouldIrregularPatchY1.i1"
		;
connectAttr "MaterialLedgerMouldIrregularPatchX.o1" "MaterialLedgerMouldIrregularPatchUU.i1"
		;
connectAttr "MaterialLedgerMouldIrregularPatchX.o1" "MaterialLedgerMouldIrregularPatchUU.i2"
		;
connectAttr "MaterialLedgerMouldIrregularPatchY.o1" "MaterialLedgerMouldIrregularPatchVV.i1"
		;
connectAttr "MaterialLedgerMouldIrregularPatchY.o1" "MaterialLedgerMouldIrregularPatchVV.i2"
		;
connectAttr "MaterialLedgerMouldIrregularPatchRadius0.o" "MaterialLedgerMouldIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialLedgerMouldIrregularPatchRadius1.o" "MaterialLedgerMouldIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialLedgerMouldIrregularPatchUU.o" "MaterialLedgerMouldIrregularPatchRadius0.i1"
		;
connectAttr "MaterialLedgerMouldIrregularPatchVV.o" "MaterialLedgerMouldIrregularPatchRadius1.i1"
		;
connectAttr "MaterialLedgerMouldFeather0.o" "MaterialLedgerMouldFeather.i1[0]";
connectAttr "MaterialLedgerMouldFeather1.o" "MaterialLedgerMouldFeather.i1[1]";
connectAttr "MaterialLedgerMouldFeather2.o" "MaterialLedgerMouldFeather.i1[2]";
connectAttr "MaterialLedgerMouldFeather3.o" "MaterialLedgerMouldFeather.i1[3]";
connectAttr "MaterialLedgerMouldIrregularPatchRadius.o1" "MaterialLedgerMouldFeather0.i1"
		;
connectAttr "MaterialLedgerMouldVelour.ocr" "MaterialLedgerMouldFeather1.i1";
connectAttr "MaterialLedgerMouldColourCloud.ocr" "MaterialLedgerMouldFeather2.i1"
		;
connectAttr "MaterialLedgerMouldFinalTooth.ocr" "MaterialLedgerMouldFeather3.i1"
		;
connectAttr "MaterialLedgerMouldFuzzMatrix.o" "MaterialLedgerMouldFuzz.uv";
connectAttr "MaterialLedgerMouldFuzzMatrix.ofs" "MaterialLedgerMouldFuzz.fs";
connectAttr "MaterialLedgerMouldColonyMatrix.o" "MaterialLedgerMouldColony.uv";
connectAttr "MaterialLedgerMouldColonyMatrix.ofs" "MaterialLedgerMouldColony.fs"
		;
connectAttr "MaterialLedgerMouldSupportToothMatrix.o" "MaterialLedgerMouldSupportTooth.uv"
		;
connectAttr "MaterialLedgerMouldSupportToothMatrix.ofs" "MaterialLedgerMouldSupportTooth.fs"
		;
connectAttr "MaterialLedgerMouldCaught0.o" "MaterialLedgerMouldCaught.i1[0]";
connectAttr "MaterialLedgerMouldCaught1.o" "MaterialLedgerMouldCaught.i1[1]";
connectAttr "MaterialLedgerMouldCaught2.o" "MaterialLedgerMouldCaught.i1[2]";
connectAttr "MaterialLedgerMouldColourCloud.ocr" "MaterialLedgerMouldCaught0.i1"
		;
connectAttr "MaterialLedgerMouldSupportTooth.ocr" "MaterialLedgerMouldCaught1.i1"
		;
connectAttr "MaterialLedgerMouldFinalTooth.ocr" "MaterialLedgerMouldCaught2.i1";
connectAttr "MaterialLedgerMouldIsland0.o" "MaterialLedgerMouldIsland.i1[0]";
connectAttr "MaterialLedgerMouldIsland1.o" "MaterialLedgerMouldIsland.i1[1]";
connectAttr "MaterialLedgerMouldIsland2.o" "MaterialLedgerMouldIsland.i1[2]";
connectAttr "MaterialLedgerMouldColony.ocr" "MaterialLedgerMouldIsland0.i1";
connectAttr "MaterialLedgerMouldVelour.ocr" "MaterialLedgerMouldIsland1.i1";
connectAttr "MaterialLedgerMouldCaught.o1" "MaterialLedgerMouldIsland2.i1";
connectAttr "MaterialLedgerMouldFilamentMatrix.o" "MaterialLedgerMouldFilament.uv"
		;
connectAttr "MaterialLedgerMouldFilamentMatrix.ofs" "MaterialLedgerMouldFilament.fs"
		;
connectAttr "MaterialLedgerMouldTuft0.o" "MaterialLedgerMouldTuft.i1[0]";
connectAttr "MaterialLedgerMouldTuft1.o" "MaterialLedgerMouldTuft.i1[1]";
connectAttr "MaterialLedgerMouldTuft2.o" "MaterialLedgerMouldTuft.i1[2]";
connectAttr "MaterialLedgerMouldIsland.o1" "MaterialLedgerMouldTuft0.i1";
connectAttr "MaterialLedgerMouldFuzz.ocr" "MaterialLedgerMouldTuft1.i1";
connectAttr "MaterialLedgerMouldFilament.ocr" "MaterialLedgerMouldTuft2.i1";
connectAttr "MaterialLedgerMouldBunches0.o" "MaterialLedgerMouldBunches.i1[0]";
connectAttr "MaterialLedgerMouldBunches1.o" "MaterialLedgerMouldBunches.i1[1]";
connectAttr "MaterialLedgerMouldBunches2.o" "MaterialLedgerMouldBunches.i1[2]";
connectAttr "MaterialLedgerMouldIsland.o1" "MaterialLedgerMouldBunches0.i1";
connectAttr "MaterialLedgerMouldFilament.ocr" "MaterialLedgerMouldBunches1.i1";
connectAttr "MaterialLedgerMouldFinalTooth.ocr" "MaterialLedgerMouldBunches2.i1"
		;
connectAttr "MaterialLedgerMouldSpots0.o" "MaterialLedgerMouldSpots.i1[0]";
connectAttr "MaterialLedgerMouldSpots1.o" "MaterialLedgerMouldSpots.i1[1]";
connectAttr "MaterialLedgerMouldSpots2.o" "MaterialLedgerMouldSpots.i1[2]";
connectAttr "MaterialLedgerMouldFinalTooth.ocr" "MaterialLedgerMouldSpots0.i1";
connectAttr "MaterialLedgerMouldSupportTooth.ocr" "MaterialLedgerMouldSpots1.i1"
		;
connectAttr "MaterialLedgerMouldFilament.ocr" "MaterialLedgerMouldSpots2.i1";
connectAttr "MaterialLedgerMouldVariegation0.o" "MaterialLedgerMouldVariegation.i1[0]"
		;
connectAttr "MaterialLedgerMouldVariegation1.o" "MaterialLedgerMouldVariegation.i1[1]"
		;
connectAttr "MaterialLedgerMouldVariegation2.o" "MaterialLedgerMouldVariegation.i1[2]"
		;
connectAttr "MaterialLedgerMouldVariegation3.o" "MaterialLedgerMouldVariegation.i1[3]"
		;
connectAttr "MaterialLedgerMouldColony.ocr" "MaterialLedgerMouldVariegation0.i1"
		;
connectAttr "MaterialLedgerMouldColourCloud.ocr" "MaterialLedgerMouldVariegation1.i1"
		;
connectAttr "MaterialLedgerMouldFilament.ocr" "MaterialLedgerMouldVariegation2.i1"
		;
connectAttr "MaterialLedgerMouldSupportTooth.ocr" "MaterialLedgerMouldVariegation3.i1"
		;
connectAttr "MaterialLedgerMouldFeather.o1" "MaterialLedgerMouldAdhering.i1";
connectAttr "MaterialLedgerMouldTuft.o1" "MaterialLedgerMouldAdhering.i2";
connectAttr "MaterialLedgerMouldAdhering.o" "MaterialLedgerMouldOccupiedLimit.ipr"
		;
connectAttr "MaterialLedgerMouldOccupiedLimit.opr" "MaterialLedgerMouldOccupied.v"
		;
connectAttr "MaterialLedgerMouldVariegation.o1" "MaterialLedgerMouldColourInputLimit.ipr"
		;
connectAttr "MaterialLedgerMouldBunches.o1" "MaterialLedgerMouldReliefInputLimit.ipr"
		;
connectAttr "MaterialLedgerMouldSpots.o1" "MaterialLedgerMouldFinishInputLimit.ipr"
		;
connectAttr "MaterialLedgerMouldColourInputLimit.opr" "MaterialLedgerMouldBody.v"
		;
connectAttr "MaterialLedgerMouldFinishInputLimit.opr" "MaterialLedgerMouldFinish.v"
		;
connectAttr "MaterialLedgerMouldReliefInputLimit.opr" "MaterialLedgerMouldFieldSection.v"
		;
connectAttr "MaterialLedgerMouldBody.oc" "MaterialLedgerMould.base_color";
connectAttr "MaterialLedgerMouldFinish.ocr" "MaterialLedgerMould.specular_roughness"
		;
connectAttr "MaterialLedgerMouldImpression.o" "MaterialLedgerMould.n";
connectAttr "MaterialLedgerMouldBody.oc" "MaterialLedgerMould.subsurface_color";
connectAttr "MaterialLedgerMouldOccupied.oc" "MaterialLedgerMould.opacity";
connectAttr "MaterialLedgerMouldFieldSection.ocr" "MaterialLedgerMouldImpression.bv"
		;
connectAttr "MaterialLedgerMould.out" "MaterialLedgerMouldCasting.ss";
connectAttr "MaterialLedgerMouldCouponShape.iog" "MaterialLedgerMouldCasting.dsm"
		 -na;
connectAttr "MaterialLedgerMouldCasting.msg" "materialInfo6.sg";
connectAttr "polyCube6.out" "polyBevel6.ip";
connectAttr "MaterialLedgerMouldCouponShape.wm" "polyBevel6.mp";
connectAttr "MaterialLedgerMouldFieldSection.ocr" "MaterialLedgerMouldRead.i1x";
connectAttr "MaterialLedgerMouldFinish.ocr" "MaterialLedgerMouldRead.i1y";
connectAttr "MaterialLedgerMouldOccupied.ocr" "MaterialLedgerMouldRead.i1z";
connectAttr "MaterialStairBloomBreadthFrame.o" "MaterialStairBloomBreadth.uv";
connectAttr "MaterialStairBloomBreadthFrame.ofs" "MaterialStairBloomBreadth.fs";
connectAttr "MaterialStairBloomLengthFrame.o" "MaterialStairBloomLength.uv";
connectAttr "MaterialStairBloomLengthFrame.ofs" "MaterialStairBloomLength.fs";
connectAttr "MaterialStairBloomColourCloudMatrix.o" "MaterialStairBloomColourCloud.uv"
		;
connectAttr "MaterialStairBloomColourCloudMatrix.ofs" "MaterialStairBloomColourCloud.fs"
		;
connectAttr "MaterialStairBloomVelourMatrix.o" "MaterialStairBloomVelour.uv";
connectAttr "MaterialStairBloomVelourMatrix.ofs" "MaterialStairBloomVelour.fs";
connectAttr "MaterialStairBloomFinalToothMatrix.o" "MaterialStairBloomFinalTooth.uv"
		;
connectAttr "MaterialStairBloomFinalToothMatrix.ofs" "MaterialStairBloomFinalTooth.fs"
		;
connectAttr "MaterialStairBloomFold0.o" "MaterialStairBloomFold.i1[0]";
connectAttr "MaterialStairBloomFold1.o" "MaterialStairBloomFold.i1[1]";
connectAttr "MaterialStairBloomFold2.o" "MaterialStairBloomFold.i1[2]";
connectAttr "MaterialStairBloomBreadth.ocr" "MaterialStairBloomFold0.i1";
connectAttr "MaterialStairBloomColourCloud.ocr" "MaterialStairBloomFold1.i1";
connectAttr "MaterialStairBloomVelour.ocr" "MaterialStairBloomFold2.i1";
connectAttr "MaterialStairBloomIrregularPatchX0.o" "MaterialStairBloomIrregularPatchX.i1[0]"
		;
connectAttr "MaterialStairBloomIrregularPatchX1.o" "MaterialStairBloomIrregularPatchX.i1[1]"
		;
connectAttr "MaterialStairBloomFold.o1" "MaterialStairBloomIrregularPatchX0.i1";
connectAttr "MaterialStairBloomLength.ocr" "MaterialStairBloomIrregularPatchX1.i1"
		;
connectAttr "MaterialStairBloomIrregularPatchY0.o" "MaterialStairBloomIrregularPatchY.i1[0]"
		;
connectAttr "MaterialStairBloomIrregularPatchY1.o" "MaterialStairBloomIrregularPatchY.i1[1]"
		;
connectAttr "MaterialStairBloomFold.o1" "MaterialStairBloomIrregularPatchY0.i1";
connectAttr "MaterialStairBloomLength.ocr" "MaterialStairBloomIrregularPatchY1.i1"
		;
connectAttr "MaterialStairBloomIrregularPatchX.o1" "MaterialStairBloomIrregularPatchUU.i1"
		;
connectAttr "MaterialStairBloomIrregularPatchX.o1" "MaterialStairBloomIrregularPatchUU.i2"
		;
connectAttr "MaterialStairBloomIrregularPatchY.o1" "MaterialStairBloomIrregularPatchVV.i1"
		;
connectAttr "MaterialStairBloomIrregularPatchY.o1" "MaterialStairBloomIrregularPatchVV.i2"
		;
connectAttr "MaterialStairBloomIrregularPatchRadius0.o" "MaterialStairBloomIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialStairBloomIrregularPatchRadius1.o" "MaterialStairBloomIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialStairBloomIrregularPatchUU.o" "MaterialStairBloomIrregularPatchRadius0.i1"
		;
connectAttr "MaterialStairBloomIrregularPatchVV.o" "MaterialStairBloomIrregularPatchRadius1.i1"
		;
connectAttr "MaterialStairBloomFeather0.o" "MaterialStairBloomFeather.i1[0]";
connectAttr "MaterialStairBloomFeather1.o" "MaterialStairBloomFeather.i1[1]";
connectAttr "MaterialStairBloomFeather2.o" "MaterialStairBloomFeather.i1[2]";
connectAttr "MaterialStairBloomFeather3.o" "MaterialStairBloomFeather.i1[3]";
connectAttr "MaterialStairBloomIrregularPatchRadius.o1" "MaterialStairBloomFeather0.i1"
		;
connectAttr "MaterialStairBloomVelour.ocr" "MaterialStairBloomFeather1.i1";
connectAttr "MaterialStairBloomColourCloud.ocr" "MaterialStairBloomFeather2.i1";
connectAttr "MaterialStairBloomFinalTooth.ocr" "MaterialStairBloomFeather3.i1";
connectAttr "MaterialStairBloomFuzzMatrix.o" "MaterialStairBloomFuzz.uv";
connectAttr "MaterialStairBloomFuzzMatrix.ofs" "MaterialStairBloomFuzz.fs";
connectAttr "MaterialStairBloomColonyMatrix.o" "MaterialStairBloomColony.uv";
connectAttr "MaterialStairBloomColonyMatrix.ofs" "MaterialStairBloomColony.fs";
connectAttr "MaterialStairBloomSupportToothMatrix.o" "MaterialStairBloomSupportTooth.uv"
		;
connectAttr "MaterialStairBloomSupportToothMatrix.ofs" "MaterialStairBloomSupportTooth.fs"
		;
connectAttr "MaterialStairBloomCaught0.o" "MaterialStairBloomCaught.i1[0]";
connectAttr "MaterialStairBloomCaught1.o" "MaterialStairBloomCaught.i1[1]";
connectAttr "MaterialStairBloomCaught2.o" "MaterialStairBloomCaught.i1[2]";
connectAttr "MaterialStairBloomColourCloud.ocr" "MaterialStairBloomCaught0.i1";
connectAttr "MaterialStairBloomSupportTooth.ocr" "MaterialStairBloomCaught1.i1";
connectAttr "MaterialStairBloomFinalTooth.ocr" "MaterialStairBloomCaught2.i1";
connectAttr "MaterialStairBloomIsland0.o" "MaterialStairBloomIsland.i1[0]";
connectAttr "MaterialStairBloomIsland1.o" "MaterialStairBloomIsland.i1[1]";
connectAttr "MaterialStairBloomIsland2.o" "MaterialStairBloomIsland.i1[2]";
connectAttr "MaterialStairBloomColony.ocr" "MaterialStairBloomIsland0.i1";
connectAttr "MaterialStairBloomVelour.ocr" "MaterialStairBloomIsland1.i1";
connectAttr "MaterialStairBloomCaught.o1" "MaterialStairBloomIsland2.i1";
connectAttr "MaterialStairBloomFilamentMatrix.o" "MaterialStairBloomFilament.uv"
		;
connectAttr "MaterialStairBloomFilamentMatrix.ofs" "MaterialStairBloomFilament.fs"
		;
connectAttr "MaterialStairBloomTuft0.o" "MaterialStairBloomTuft.i1[0]";
connectAttr "MaterialStairBloomTuft1.o" "MaterialStairBloomTuft.i1[1]";
connectAttr "MaterialStairBloomTuft2.o" "MaterialStairBloomTuft.i1[2]";
connectAttr "MaterialStairBloomIsland.o1" "MaterialStairBloomTuft0.i1";
connectAttr "MaterialStairBloomFuzz.ocr" "MaterialStairBloomTuft1.i1";
connectAttr "MaterialStairBloomFilament.ocr" "MaterialStairBloomTuft2.i1";
connectAttr "MaterialStairBloomBunches0.o" "MaterialStairBloomBunches.i1[0]";
connectAttr "MaterialStairBloomBunches1.o" "MaterialStairBloomBunches.i1[1]";
connectAttr "MaterialStairBloomBunches2.o" "MaterialStairBloomBunches.i1[2]";
connectAttr "MaterialStairBloomIsland.o1" "MaterialStairBloomBunches0.i1";
connectAttr "MaterialStairBloomFilament.ocr" "MaterialStairBloomBunches1.i1";
connectAttr "MaterialStairBloomFinalTooth.ocr" "MaterialStairBloomBunches2.i1";
connectAttr "MaterialStairBloomSpots0.o" "MaterialStairBloomSpots.i1[0]";
connectAttr "MaterialStairBloomSpots1.o" "MaterialStairBloomSpots.i1[1]";
connectAttr "MaterialStairBloomSpots2.o" "MaterialStairBloomSpots.i1[2]";
connectAttr "MaterialStairBloomFinalTooth.ocr" "MaterialStairBloomSpots0.i1";
connectAttr "MaterialStairBloomSupportTooth.ocr" "MaterialStairBloomSpots1.i1";
connectAttr "MaterialStairBloomFilament.ocr" "MaterialStairBloomSpots2.i1";
connectAttr "MaterialStairBloomVariegation0.o" "MaterialStairBloomVariegation.i1[0]"
		;
connectAttr "MaterialStairBloomVariegation1.o" "MaterialStairBloomVariegation.i1[1]"
		;
connectAttr "MaterialStairBloomVariegation2.o" "MaterialStairBloomVariegation.i1[2]"
		;
connectAttr "MaterialStairBloomVariegation3.o" "MaterialStairBloomVariegation.i1[3]"
		;
connectAttr "MaterialStairBloomColony.ocr" "MaterialStairBloomVariegation0.i1";
connectAttr "MaterialStairBloomColourCloud.ocr" "MaterialStairBloomVariegation1.i1"
		;
connectAttr "MaterialStairBloomFilament.ocr" "MaterialStairBloomVariegation2.i1"
		;
connectAttr "MaterialStairBloomSupportTooth.ocr" "MaterialStairBloomVariegation3.i1"
		;
connectAttr "MaterialStairBloomFeather.o1" "MaterialStairBloomAdhering.i1";
connectAttr "MaterialStairBloomTuft.o1" "MaterialStairBloomAdhering.i2";
connectAttr "MaterialStairBloomAdhering.o" "MaterialStairBloomOccupiedLimit.ipr"
		;
connectAttr "MaterialStairBloomOccupiedLimit.opr" "MaterialStairBloomOccupied.v"
		;
connectAttr "MaterialStairBloomVariegation.o1" "MaterialStairBloomColourInputLimit.ipr"
		;
connectAttr "MaterialStairBloomBunches.o1" "MaterialStairBloomReliefInputLimit.ipr"
		;
connectAttr "MaterialStairBloomSpots.o1" "MaterialStairBloomFinishInputLimit.ipr"
		;
connectAttr "MaterialStairBloomColourInputLimit.opr" "MaterialStairBloomBody.v";
connectAttr "MaterialStairBloomFinishInputLimit.opr" "MaterialStairBloomFinish.v"
		;
connectAttr "MaterialStairBloomReliefInputLimit.opr" "MaterialStairBloomFieldSection.v"
		;
connectAttr "MaterialStairBloomBody.oc" "MaterialStairBloom.base_color";
connectAttr "MaterialStairBloomFinish.ocr" "MaterialStairBloom.specular_roughness"
		;
connectAttr "MaterialStairBloomImpression.o" "MaterialStairBloom.n";
connectAttr "MaterialStairBloomBody.oc" "MaterialStairBloom.subsurface_color";
connectAttr "MaterialStairBloomOccupied.oc" "MaterialStairBloom.opacity";
connectAttr "MaterialStairBloomFieldSection.ocr" "MaterialStairBloomImpression.bv"
		;
connectAttr "MaterialStairBloom.out" "MaterialStairBloomCasting.ss";
connectAttr "MaterialStairBloomCouponShape.iog" "MaterialStairBloomCasting.dsm" 
		-na;
connectAttr "MaterialStairBloomCasting.msg" "materialInfo7.sg";
connectAttr "polyCube7.out" "polyBevel7.ip";
connectAttr "MaterialStairBloomCouponShape.wm" "polyBevel7.mp";
connectAttr "MaterialStairBloomFieldSection.ocr" "MaterialStairBloomRead.i1x";
connectAttr "MaterialStairBloomFinish.ocr" "MaterialStairBloomRead.i1y";
connectAttr "MaterialStairBloomOccupied.ocr" "MaterialStairBloomRead.i1z";
connectAttr "MaterialHollandFleckBreadthFrame.o" "MaterialHollandFleckBreadth.uv"
		;
connectAttr "MaterialHollandFleckBreadthFrame.ofs" "MaterialHollandFleckBreadth.fs"
		;
connectAttr "MaterialHollandFleckLengthFrame.o" "MaterialHollandFleckLength.uv";
connectAttr "MaterialHollandFleckLengthFrame.ofs" "MaterialHollandFleckLength.fs"
		;
connectAttr "MaterialHollandFleckColourCloudMatrix.o" "MaterialHollandFleckColourCloud.uv"
		;
connectAttr "MaterialHollandFleckColourCloudMatrix.ofs" "MaterialHollandFleckColourCloud.fs"
		;
connectAttr "MaterialHollandFleckVelourMatrix.o" "MaterialHollandFleckVelour.uv"
		;
connectAttr "MaterialHollandFleckVelourMatrix.ofs" "MaterialHollandFleckVelour.fs"
		;
connectAttr "MaterialHollandFleckFinalToothMatrix.o" "MaterialHollandFleckFinalTooth.uv"
		;
connectAttr "MaterialHollandFleckFinalToothMatrix.ofs" "MaterialHollandFleckFinalTooth.fs"
		;
connectAttr "MaterialHollandFleckFold0.o" "MaterialHollandFleckFold.i1[0]";
connectAttr "MaterialHollandFleckFold1.o" "MaterialHollandFleckFold.i1[1]";
connectAttr "MaterialHollandFleckFold2.o" "MaterialHollandFleckFold.i1[2]";
connectAttr "MaterialHollandFleckBreadth.ocr" "MaterialHollandFleckFold0.i1";
connectAttr "MaterialHollandFleckColourCloud.ocr" "MaterialHollandFleckFold1.i1"
		;
connectAttr "MaterialHollandFleckVelour.ocr" "MaterialHollandFleckFold2.i1";
connectAttr "MaterialHollandFleckIrregularPatchX0.o" "MaterialHollandFleckIrregularPatchX.i1[0]"
		;
connectAttr "MaterialHollandFleckIrregularPatchX1.o" "MaterialHollandFleckIrregularPatchX.i1[1]"
		;
connectAttr "MaterialHollandFleckFold.o1" "MaterialHollandFleckIrregularPatchX0.i1"
		;
connectAttr "MaterialHollandFleckLength.ocr" "MaterialHollandFleckIrregularPatchX1.i1"
		;
connectAttr "MaterialHollandFleckIrregularPatchY0.o" "MaterialHollandFleckIrregularPatchY.i1[0]"
		;
connectAttr "MaterialHollandFleckIrregularPatchY1.o" "MaterialHollandFleckIrregularPatchY.i1[1]"
		;
connectAttr "MaterialHollandFleckFold.o1" "MaterialHollandFleckIrregularPatchY0.i1"
		;
connectAttr "MaterialHollandFleckLength.ocr" "MaterialHollandFleckIrregularPatchY1.i1"
		;
connectAttr "MaterialHollandFleckIrregularPatchX.o1" "MaterialHollandFleckIrregularPatchUU.i1"
		;
connectAttr "MaterialHollandFleckIrregularPatchX.o1" "MaterialHollandFleckIrregularPatchUU.i2"
		;
connectAttr "MaterialHollandFleckIrregularPatchY.o1" "MaterialHollandFleckIrregularPatchVV.i1"
		;
connectAttr "MaterialHollandFleckIrregularPatchY.o1" "MaterialHollandFleckIrregularPatchVV.i2"
		;
connectAttr "MaterialHollandFleckIrregularPatchRadius0.o" "MaterialHollandFleckIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialHollandFleckIrregularPatchRadius1.o" "MaterialHollandFleckIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialHollandFleckIrregularPatchUU.o" "MaterialHollandFleckIrregularPatchRadius0.i1"
		;
connectAttr "MaterialHollandFleckIrregularPatchVV.o" "MaterialHollandFleckIrregularPatchRadius1.i1"
		;
connectAttr "MaterialHollandFleckFeather0.o" "MaterialHollandFleckFeather.i1[0]"
		;
connectAttr "MaterialHollandFleckFeather1.o" "MaterialHollandFleckFeather.i1[1]"
		;
connectAttr "MaterialHollandFleckFeather2.o" "MaterialHollandFleckFeather.i1[2]"
		;
connectAttr "MaterialHollandFleckFeather3.o" "MaterialHollandFleckFeather.i1[3]"
		;
connectAttr "MaterialHollandFleckIrregularPatchRadius.o1" "MaterialHollandFleckFeather0.i1"
		;
connectAttr "MaterialHollandFleckVelour.ocr" "MaterialHollandFleckFeather1.i1";
connectAttr "MaterialHollandFleckColourCloud.ocr" "MaterialHollandFleckFeather2.i1"
		;
connectAttr "MaterialHollandFleckFinalTooth.ocr" "MaterialHollandFleckFeather3.i1"
		;
connectAttr "MaterialHollandFleckFuzzMatrix.o" "MaterialHollandFleckFuzz.uv";
connectAttr "MaterialHollandFleckFuzzMatrix.ofs" "MaterialHollandFleckFuzz.fs";
connectAttr "MaterialHollandFleckColonyMatrix.o" "MaterialHollandFleckColony.uv"
		;
connectAttr "MaterialHollandFleckColonyMatrix.ofs" "MaterialHollandFleckColony.fs"
		;
connectAttr "MaterialHollandFleckSupportToothMatrix.o" "MaterialHollandFleckSupportTooth.uv"
		;
connectAttr "MaterialHollandFleckSupportToothMatrix.ofs" "MaterialHollandFleckSupportTooth.fs"
		;
connectAttr "MaterialHollandFleckCaught0.o" "MaterialHollandFleckCaught.i1[0]";
connectAttr "MaterialHollandFleckCaught1.o" "MaterialHollandFleckCaught.i1[1]";
connectAttr "MaterialHollandFleckCaught2.o" "MaterialHollandFleckCaught.i1[2]";
connectAttr "MaterialHollandFleckColourCloud.ocr" "MaterialHollandFleckCaught0.i1"
		;
connectAttr "MaterialHollandFleckSupportTooth.ocr" "MaterialHollandFleckCaught1.i1"
		;
connectAttr "MaterialHollandFleckFinalTooth.ocr" "MaterialHollandFleckCaught2.i1"
		;
connectAttr "MaterialHollandFleckIsland0.o" "MaterialHollandFleckIsland.i1[0]";
connectAttr "MaterialHollandFleckIsland1.o" "MaterialHollandFleckIsland.i1[1]";
connectAttr "MaterialHollandFleckIsland2.o" "MaterialHollandFleckIsland.i1[2]";
connectAttr "MaterialHollandFleckColony.ocr" "MaterialHollandFleckIsland0.i1";
connectAttr "MaterialHollandFleckVelour.ocr" "MaterialHollandFleckIsland1.i1";
connectAttr "MaterialHollandFleckCaught.o1" "MaterialHollandFleckIsland2.i1";
connectAttr "MaterialHollandFleckFilamentMatrix.o" "MaterialHollandFleckFilament.uv"
		;
connectAttr "MaterialHollandFleckFilamentMatrix.ofs" "MaterialHollandFleckFilament.fs"
		;
connectAttr "MaterialHollandFleckTuft0.o" "MaterialHollandFleckTuft.i1[0]";
connectAttr "MaterialHollandFleckTuft1.o" "MaterialHollandFleckTuft.i1[1]";
connectAttr "MaterialHollandFleckTuft2.o" "MaterialHollandFleckTuft.i1[2]";
connectAttr "MaterialHollandFleckIsland.o1" "MaterialHollandFleckTuft0.i1";
connectAttr "MaterialHollandFleckFuzz.ocr" "MaterialHollandFleckTuft1.i1";
connectAttr "MaterialHollandFleckFilament.ocr" "MaterialHollandFleckTuft2.i1";
connectAttr "MaterialHollandFleckBunches0.o" "MaterialHollandFleckBunches.i1[0]"
		;
connectAttr "MaterialHollandFleckBunches1.o" "MaterialHollandFleckBunches.i1[1]"
		;
connectAttr "MaterialHollandFleckBunches2.o" "MaterialHollandFleckBunches.i1[2]"
		;
connectAttr "MaterialHollandFleckIsland.o1" "MaterialHollandFleckBunches0.i1";
connectAttr "MaterialHollandFleckFilament.ocr" "MaterialHollandFleckBunches1.i1"
		;
connectAttr "MaterialHollandFleckFinalTooth.ocr" "MaterialHollandFleckBunches2.i1"
		;
connectAttr "MaterialHollandFleckSpots0.o" "MaterialHollandFleckSpots.i1[0]";
connectAttr "MaterialHollandFleckSpots1.o" "MaterialHollandFleckSpots.i1[1]";
connectAttr "MaterialHollandFleckSpots2.o" "MaterialHollandFleckSpots.i1[2]";
connectAttr "MaterialHollandFleckFinalTooth.ocr" "MaterialHollandFleckSpots0.i1"
		;
connectAttr "MaterialHollandFleckSupportTooth.ocr" "MaterialHollandFleckSpots1.i1"
		;
connectAttr "MaterialHollandFleckFilament.ocr" "MaterialHollandFleckSpots2.i1";
connectAttr "MaterialHollandFleckVariegation0.o" "MaterialHollandFleckVariegation.i1[0]"
		;
connectAttr "MaterialHollandFleckVariegation1.o" "MaterialHollandFleckVariegation.i1[1]"
		;
connectAttr "MaterialHollandFleckVariegation2.o" "MaterialHollandFleckVariegation.i1[2]"
		;
connectAttr "MaterialHollandFleckVariegation3.o" "MaterialHollandFleckVariegation.i1[3]"
		;
connectAttr "MaterialHollandFleckColony.ocr" "MaterialHollandFleckVariegation0.i1"
		;
connectAttr "MaterialHollandFleckColourCloud.ocr" "MaterialHollandFleckVariegation1.i1"
		;
connectAttr "MaterialHollandFleckFilament.ocr" "MaterialHollandFleckVariegation2.i1"
		;
connectAttr "MaterialHollandFleckSupportTooth.ocr" "MaterialHollandFleckVariegation3.i1"
		;
connectAttr "MaterialHollandFleckFeather.o1" "MaterialHollandFleckAdhering.i1";
connectAttr "MaterialHollandFleckTuft.o1" "MaterialHollandFleckAdhering.i2";
connectAttr "MaterialHollandFleckAdhering.o" "MaterialHollandFleckOccupiedLimit.ipr"
		;
connectAttr "MaterialHollandFleckOccupiedLimit.opr" "MaterialHollandFleckOccupied.v"
		;
connectAttr "MaterialHollandFleckVariegation.o1" "MaterialHollandFleckColourInputLimit.ipr"
		;
connectAttr "MaterialHollandFleckBunches.o1" "MaterialHollandFleckReliefInputLimit.ipr"
		;
connectAttr "MaterialHollandFleckSpots.o1" "MaterialHollandFleckFinishInputLimit.ipr"
		;
connectAttr "MaterialHollandFleckColourInputLimit.opr" "MaterialHollandFleckBody.v"
		;
connectAttr "MaterialHollandFleckFinishInputLimit.opr" "MaterialHollandFleckFinish.v"
		;
connectAttr "MaterialHollandFleckReliefInputLimit.opr" "MaterialHollandFleckFieldSection.v"
		;
connectAttr "MaterialHollandFleckBody.oc" "MaterialHollandFleck.base_color";
connectAttr "MaterialHollandFleckFinish.ocr" "MaterialHollandFleck.specular_roughness"
		;
connectAttr "MaterialHollandFleckImpression.o" "MaterialHollandFleck.n";
connectAttr "MaterialHollandFleckBody.oc" "MaterialHollandFleck.subsurface_color"
		;
connectAttr "MaterialHollandFleckOccupied.oc" "MaterialHollandFleck.opacity";
connectAttr "MaterialHollandFleckFieldSection.ocr" "MaterialHollandFleckImpression.bv"
		;
connectAttr "MaterialHollandFleck.out" "MaterialHollandFleckCasting.ss";
connectAttr "MaterialHollandFleckCouponShape.iog" "MaterialHollandFleckCasting.dsm"
		 -na;
connectAttr "MaterialHollandFleckCasting.msg" "materialInfo8.sg";
connectAttr "polyCube8.out" "polyBevel8.ip";
connectAttr "MaterialHollandFleckCouponShape.wm" "polyBevel8.mp";
connectAttr "MaterialHollandFleckFieldSection.ocr" "MaterialHollandFleckRead.i1x"
		;
connectAttr "MaterialHollandFleckFinish.ocr" "MaterialHollandFleckRead.i1y";
connectAttr "MaterialHollandFleckOccupied.ocr" "MaterialHollandFleckRead.i1z";
connectAttr "MaterialSackTuftBreadthFrame.o" "MaterialSackTuftBreadth.uv";
connectAttr "MaterialSackTuftBreadthFrame.ofs" "MaterialSackTuftBreadth.fs";
connectAttr "MaterialSackTuftLengthFrame.o" "MaterialSackTuftLength.uv";
connectAttr "MaterialSackTuftLengthFrame.ofs" "MaterialSackTuftLength.fs";
connectAttr "MaterialSackTuftColourCloudMatrix.o" "MaterialSackTuftColourCloud.uv"
		;
connectAttr "MaterialSackTuftColourCloudMatrix.ofs" "MaterialSackTuftColourCloud.fs"
		;
connectAttr "MaterialSackTuftVelourMatrix.o" "MaterialSackTuftVelour.uv";
connectAttr "MaterialSackTuftVelourMatrix.ofs" "MaterialSackTuftVelour.fs";
connectAttr "MaterialSackTuftFinalToothMatrix.o" "MaterialSackTuftFinalTooth.uv"
		;
connectAttr "MaterialSackTuftFinalToothMatrix.ofs" "MaterialSackTuftFinalTooth.fs"
		;
connectAttr "MaterialSackTuftFold0.o" "MaterialSackTuftFold.i1[0]";
connectAttr "MaterialSackTuftFold1.o" "MaterialSackTuftFold.i1[1]";
connectAttr "MaterialSackTuftFold2.o" "MaterialSackTuftFold.i1[2]";
connectAttr "MaterialSackTuftBreadth.ocr" "MaterialSackTuftFold0.i1";
connectAttr "MaterialSackTuftColourCloud.ocr" "MaterialSackTuftFold1.i1";
connectAttr "MaterialSackTuftVelour.ocr" "MaterialSackTuftFold2.i1";
connectAttr "MaterialSackTuftIrregularPatchX0.o" "MaterialSackTuftIrregularPatchX.i1[0]"
		;
connectAttr "MaterialSackTuftIrregularPatchX1.o" "MaterialSackTuftIrregularPatchX.i1[1]"
		;
connectAttr "MaterialSackTuftFold.o1" "MaterialSackTuftIrregularPatchX0.i1";
connectAttr "MaterialSackTuftLength.ocr" "MaterialSackTuftIrregularPatchX1.i1";
connectAttr "MaterialSackTuftIrregularPatchY0.o" "MaterialSackTuftIrregularPatchY.i1[0]"
		;
connectAttr "MaterialSackTuftIrregularPatchY1.o" "MaterialSackTuftIrregularPatchY.i1[1]"
		;
connectAttr "MaterialSackTuftFold.o1" "MaterialSackTuftIrregularPatchY0.i1";
connectAttr "MaterialSackTuftLength.ocr" "MaterialSackTuftIrregularPatchY1.i1";
connectAttr "MaterialSackTuftIrregularPatchX.o1" "MaterialSackTuftIrregularPatchUU.i1"
		;
connectAttr "MaterialSackTuftIrregularPatchX.o1" "MaterialSackTuftIrregularPatchUU.i2"
		;
connectAttr "MaterialSackTuftIrregularPatchY.o1" "MaterialSackTuftIrregularPatchVV.i1"
		;
connectAttr "MaterialSackTuftIrregularPatchY.o1" "MaterialSackTuftIrregularPatchVV.i2"
		;
connectAttr "MaterialSackTuftIrregularPatchRadius0.o" "MaterialSackTuftIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialSackTuftIrregularPatchRadius1.o" "MaterialSackTuftIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialSackTuftIrregularPatchUU.o" "MaterialSackTuftIrregularPatchRadius0.i1"
		;
connectAttr "MaterialSackTuftIrregularPatchVV.o" "MaterialSackTuftIrregularPatchRadius1.i1"
		;
connectAttr "MaterialSackTuftFeather0.o" "MaterialSackTuftFeather.i1[0]";
connectAttr "MaterialSackTuftFeather1.o" "MaterialSackTuftFeather.i1[1]";
connectAttr "MaterialSackTuftFeather2.o" "MaterialSackTuftFeather.i1[2]";
connectAttr "MaterialSackTuftFeather3.o" "MaterialSackTuftFeather.i1[3]";
connectAttr "MaterialSackTuftIrregularPatchRadius.o1" "MaterialSackTuftFeather0.i1"
		;
connectAttr "MaterialSackTuftVelour.ocr" "MaterialSackTuftFeather1.i1";
connectAttr "MaterialSackTuftColourCloud.ocr" "MaterialSackTuftFeather2.i1";
connectAttr "MaterialSackTuftFinalTooth.ocr" "MaterialSackTuftFeather3.i1";
connectAttr "MaterialSackTuftFuzzMatrix.o" "MaterialSackTuftFuzz.uv";
connectAttr "MaterialSackTuftFuzzMatrix.ofs" "MaterialSackTuftFuzz.fs";
connectAttr "MaterialSackTuftColonyMatrix.o" "MaterialSackTuftColony.uv";
connectAttr "MaterialSackTuftColonyMatrix.ofs" "MaterialSackTuftColony.fs";
connectAttr "MaterialSackTuftSupportToothMatrix.o" "MaterialSackTuftSupportTooth.uv"
		;
connectAttr "MaterialSackTuftSupportToothMatrix.ofs" "MaterialSackTuftSupportTooth.fs"
		;
connectAttr "MaterialSackTuftCaught0.o" "MaterialSackTuftCaught.i1[0]";
connectAttr "MaterialSackTuftCaught1.o" "MaterialSackTuftCaught.i1[1]";
connectAttr "MaterialSackTuftCaught2.o" "MaterialSackTuftCaught.i1[2]";
connectAttr "MaterialSackTuftColourCloud.ocr" "MaterialSackTuftCaught0.i1";
connectAttr "MaterialSackTuftSupportTooth.ocr" "MaterialSackTuftCaught1.i1";
connectAttr "MaterialSackTuftFinalTooth.ocr" "MaterialSackTuftCaught2.i1";
connectAttr "MaterialSackTuftIsland0.o" "MaterialSackTuftIsland.i1[0]";
connectAttr "MaterialSackTuftIsland1.o" "MaterialSackTuftIsland.i1[1]";
connectAttr "MaterialSackTuftIsland2.o" "MaterialSackTuftIsland.i1[2]";
connectAttr "MaterialSackTuftColony.ocr" "MaterialSackTuftIsland0.i1";
connectAttr "MaterialSackTuftVelour.ocr" "MaterialSackTuftIsland1.i1";
connectAttr "MaterialSackTuftCaught.o1" "MaterialSackTuftIsland2.i1";
connectAttr "MaterialSackTuftFilamentMatrix.o" "MaterialSackTuftFilament.uv";
connectAttr "MaterialSackTuftFilamentMatrix.ofs" "MaterialSackTuftFilament.fs";
connectAttr "MaterialSackTuftTuft0.o" "MaterialSackTuftTuft.i1[0]";
connectAttr "MaterialSackTuftTuft1.o" "MaterialSackTuftTuft.i1[1]";
connectAttr "MaterialSackTuftTuft2.o" "MaterialSackTuftTuft.i1[2]";
connectAttr "MaterialSackTuftIsland.o1" "MaterialSackTuftTuft0.i1";
connectAttr "MaterialSackTuftFuzz.ocr" "MaterialSackTuftTuft1.i1";
connectAttr "MaterialSackTuftFilament.ocr" "MaterialSackTuftTuft2.i1";
connectAttr "MaterialSackTuftBunches0.o" "MaterialSackTuftBunches.i1[0]";
connectAttr "MaterialSackTuftBunches1.o" "MaterialSackTuftBunches.i1[1]";
connectAttr "MaterialSackTuftBunches2.o" "MaterialSackTuftBunches.i1[2]";
connectAttr "MaterialSackTuftIsland.o1" "MaterialSackTuftBunches0.i1";
connectAttr "MaterialSackTuftFilament.ocr" "MaterialSackTuftBunches1.i1";
connectAttr "MaterialSackTuftFinalTooth.ocr" "MaterialSackTuftBunches2.i1";
connectAttr "MaterialSackTuftSpots0.o" "MaterialSackTuftSpots.i1[0]";
connectAttr "MaterialSackTuftSpots1.o" "MaterialSackTuftSpots.i1[1]";
connectAttr "MaterialSackTuftSpots2.o" "MaterialSackTuftSpots.i1[2]";
connectAttr "MaterialSackTuftFinalTooth.ocr" "MaterialSackTuftSpots0.i1";
connectAttr "MaterialSackTuftSupportTooth.ocr" "MaterialSackTuftSpots1.i1";
connectAttr "MaterialSackTuftFilament.ocr" "MaterialSackTuftSpots2.i1";
connectAttr "MaterialSackTuftVariegation0.o" "MaterialSackTuftVariegation.i1[0]"
		;
connectAttr "MaterialSackTuftVariegation1.o" "MaterialSackTuftVariegation.i1[1]"
		;
connectAttr "MaterialSackTuftVariegation2.o" "MaterialSackTuftVariegation.i1[2]"
		;
connectAttr "MaterialSackTuftVariegation3.o" "MaterialSackTuftVariegation.i1[3]"
		;
connectAttr "MaterialSackTuftColony.ocr" "MaterialSackTuftVariegation0.i1";
connectAttr "MaterialSackTuftColourCloud.ocr" "MaterialSackTuftVariegation1.i1";
connectAttr "MaterialSackTuftFilament.ocr" "MaterialSackTuftVariegation2.i1";
connectAttr "MaterialSackTuftSupportTooth.ocr" "MaterialSackTuftVariegation3.i1"
		;
connectAttr "MaterialSackTuftFeather.o1" "MaterialSackTuftAdhering.i1";
connectAttr "MaterialSackTuftTuft.o1" "MaterialSackTuftAdhering.i2";
connectAttr "MaterialSackTuftAdhering.o" "MaterialSackTuftOccupiedLimit.ipr";
connectAttr "MaterialSackTuftOccupiedLimit.opr" "MaterialSackTuftOccupied.v";
connectAttr "MaterialSackTuftVariegation.o1" "MaterialSackTuftColourInputLimit.ipr"
		;
connectAttr "MaterialSackTuftBunches.o1" "MaterialSackTuftReliefInputLimit.ipr";
connectAttr "MaterialSackTuftSpots.o1" "MaterialSackTuftFinishInputLimit.ipr";
connectAttr "MaterialSackTuftColourInputLimit.opr" "MaterialSackTuftBody.v";
connectAttr "MaterialSackTuftFinishInputLimit.opr" "MaterialSackTuftFinish.v";
connectAttr "MaterialSackTuftReliefInputLimit.opr" "MaterialSackTuftFieldSection.v"
		;
connectAttr "MaterialSackTuftBody.oc" "MaterialSackTuft.base_color";
connectAttr "MaterialSackTuftFinish.ocr" "MaterialSackTuft.specular_roughness";
connectAttr "MaterialSackTuftImpression.o" "MaterialSackTuft.n";
connectAttr "MaterialSackTuftBody.oc" "MaterialSackTuft.subsurface_color";
connectAttr "MaterialSackTuftOccupied.oc" "MaterialSackTuft.opacity";
connectAttr "MaterialSackTuftFieldSection.ocr" "MaterialSackTuftImpression.bv";
connectAttr "MaterialSackTuft.out" "MaterialSackTuftCasting.ss";
connectAttr "MaterialSackTuftCouponShape.iog" "MaterialSackTuftCasting.dsm" -na;
connectAttr "MaterialSackTuftCasting.msg" "materialInfo9.sg";
connectAttr "polyCube9.out" "polyBevel9.ip";
connectAttr "MaterialSackTuftCouponShape.wm" "polyBevel9.mp";
connectAttr "MaterialSackTuftFieldSection.ocr" "MaterialSackTuftRead.i1x";
connectAttr "MaterialSackTuftFinish.ocr" "MaterialSackTuftRead.i1y";
connectAttr "MaterialSackTuftOccupied.ocr" "MaterialSackTuftRead.i1z";
connectAttr "MaterialHarnessBloomBreadthFrame.o" "MaterialHarnessBloomBreadth.uv"
		;
connectAttr "MaterialHarnessBloomBreadthFrame.ofs" "MaterialHarnessBloomBreadth.fs"
		;
connectAttr "MaterialHarnessBloomLengthFrame.o" "MaterialHarnessBloomLength.uv";
connectAttr "MaterialHarnessBloomLengthFrame.ofs" "MaterialHarnessBloomLength.fs"
		;
connectAttr "MaterialHarnessBloomColourCloudMatrix.o" "MaterialHarnessBloomColourCloud.uv"
		;
connectAttr "MaterialHarnessBloomColourCloudMatrix.ofs" "MaterialHarnessBloomColourCloud.fs"
		;
connectAttr "MaterialHarnessBloomVelourMatrix.o" "MaterialHarnessBloomVelour.uv"
		;
connectAttr "MaterialHarnessBloomVelourMatrix.ofs" "MaterialHarnessBloomVelour.fs"
		;
connectAttr "MaterialHarnessBloomFinalToothMatrix.o" "MaterialHarnessBloomFinalTooth.uv"
		;
connectAttr "MaterialHarnessBloomFinalToothMatrix.ofs" "MaterialHarnessBloomFinalTooth.fs"
		;
connectAttr "MaterialHarnessBloomFold0.o" "MaterialHarnessBloomFold.i1[0]";
connectAttr "MaterialHarnessBloomFold1.o" "MaterialHarnessBloomFold.i1[1]";
connectAttr "MaterialHarnessBloomFold2.o" "MaterialHarnessBloomFold.i1[2]";
connectAttr "MaterialHarnessBloomBreadth.ocr" "MaterialHarnessBloomFold0.i1";
connectAttr "MaterialHarnessBloomColourCloud.ocr" "MaterialHarnessBloomFold1.i1"
		;
connectAttr "MaterialHarnessBloomVelour.ocr" "MaterialHarnessBloomFold2.i1";
connectAttr "MaterialHarnessBloomIrregularPatchX0.o" "MaterialHarnessBloomIrregularPatchX.i1[0]"
		;
connectAttr "MaterialHarnessBloomIrregularPatchX1.o" "MaterialHarnessBloomIrregularPatchX.i1[1]"
		;
connectAttr "MaterialHarnessBloomFold.o1" "MaterialHarnessBloomIrregularPatchX0.i1"
		;
connectAttr "MaterialHarnessBloomLength.ocr" "MaterialHarnessBloomIrregularPatchX1.i1"
		;
connectAttr "MaterialHarnessBloomIrregularPatchY0.o" "MaterialHarnessBloomIrregularPatchY.i1[0]"
		;
connectAttr "MaterialHarnessBloomIrregularPatchY1.o" "MaterialHarnessBloomIrregularPatchY.i1[1]"
		;
connectAttr "MaterialHarnessBloomFold.o1" "MaterialHarnessBloomIrregularPatchY0.i1"
		;
connectAttr "MaterialHarnessBloomLength.ocr" "MaterialHarnessBloomIrregularPatchY1.i1"
		;
connectAttr "MaterialHarnessBloomIrregularPatchX.o1" "MaterialHarnessBloomIrregularPatchUU.i1"
		;
connectAttr "MaterialHarnessBloomIrregularPatchX.o1" "MaterialHarnessBloomIrregularPatchUU.i2"
		;
connectAttr "MaterialHarnessBloomIrregularPatchY.o1" "MaterialHarnessBloomIrregularPatchVV.i1"
		;
connectAttr "MaterialHarnessBloomIrregularPatchY.o1" "MaterialHarnessBloomIrregularPatchVV.i2"
		;
connectAttr "MaterialHarnessBloomIrregularPatchRadius0.o" "MaterialHarnessBloomIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialHarnessBloomIrregularPatchRadius1.o" "MaterialHarnessBloomIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialHarnessBloomIrregularPatchUU.o" "MaterialHarnessBloomIrregularPatchRadius0.i1"
		;
connectAttr "MaterialHarnessBloomIrregularPatchVV.o" "MaterialHarnessBloomIrregularPatchRadius1.i1"
		;
connectAttr "MaterialHarnessBloomFeather0.o" "MaterialHarnessBloomFeather.i1[0]"
		;
connectAttr "MaterialHarnessBloomFeather1.o" "MaterialHarnessBloomFeather.i1[1]"
		;
connectAttr "MaterialHarnessBloomFeather2.o" "MaterialHarnessBloomFeather.i1[2]"
		;
connectAttr "MaterialHarnessBloomFeather3.o" "MaterialHarnessBloomFeather.i1[3]"
		;
connectAttr "MaterialHarnessBloomIrregularPatchRadius.o1" "MaterialHarnessBloomFeather0.i1"
		;
connectAttr "MaterialHarnessBloomVelour.ocr" "MaterialHarnessBloomFeather1.i1";
connectAttr "MaterialHarnessBloomColourCloud.ocr" "MaterialHarnessBloomFeather2.i1"
		;
connectAttr "MaterialHarnessBloomFinalTooth.ocr" "MaterialHarnessBloomFeather3.i1"
		;
connectAttr "MaterialHarnessBloomFuzzMatrix.o" "MaterialHarnessBloomFuzz.uv";
connectAttr "MaterialHarnessBloomFuzzMatrix.ofs" "MaterialHarnessBloomFuzz.fs";
connectAttr "MaterialHarnessBloomColonyMatrix.o" "MaterialHarnessBloomColony.uv"
		;
connectAttr "MaterialHarnessBloomColonyMatrix.ofs" "MaterialHarnessBloomColony.fs"
		;
connectAttr "MaterialHarnessBloomSupportToothMatrix.o" "MaterialHarnessBloomSupportTooth.uv"
		;
connectAttr "MaterialHarnessBloomSupportToothMatrix.ofs" "MaterialHarnessBloomSupportTooth.fs"
		;
connectAttr "MaterialHarnessBloomCaught0.o" "MaterialHarnessBloomCaught.i1[0]";
connectAttr "MaterialHarnessBloomCaught1.o" "MaterialHarnessBloomCaught.i1[1]";
connectAttr "MaterialHarnessBloomCaught2.o" "MaterialHarnessBloomCaught.i1[2]";
connectAttr "MaterialHarnessBloomColourCloud.ocr" "MaterialHarnessBloomCaught0.i1"
		;
connectAttr "MaterialHarnessBloomSupportTooth.ocr" "MaterialHarnessBloomCaught1.i1"
		;
connectAttr "MaterialHarnessBloomFinalTooth.ocr" "MaterialHarnessBloomCaught2.i1"
		;
connectAttr "MaterialHarnessBloomIsland0.o" "MaterialHarnessBloomIsland.i1[0]";
connectAttr "MaterialHarnessBloomIsland1.o" "MaterialHarnessBloomIsland.i1[1]";
connectAttr "MaterialHarnessBloomIsland2.o" "MaterialHarnessBloomIsland.i1[2]";
connectAttr "MaterialHarnessBloomColony.ocr" "MaterialHarnessBloomIsland0.i1";
connectAttr "MaterialHarnessBloomVelour.ocr" "MaterialHarnessBloomIsland1.i1";
connectAttr "MaterialHarnessBloomCaught.o1" "MaterialHarnessBloomIsland2.i1";
connectAttr "MaterialHarnessBloomFilamentMatrix.o" "MaterialHarnessBloomFilament.uv"
		;
connectAttr "MaterialHarnessBloomFilamentMatrix.ofs" "MaterialHarnessBloomFilament.fs"
		;
connectAttr "MaterialHarnessBloomTuft0.o" "MaterialHarnessBloomTuft.i1[0]";
connectAttr "MaterialHarnessBloomTuft1.o" "MaterialHarnessBloomTuft.i1[1]";
connectAttr "MaterialHarnessBloomTuft2.o" "MaterialHarnessBloomTuft.i1[2]";
connectAttr "MaterialHarnessBloomIsland.o1" "MaterialHarnessBloomTuft0.i1";
connectAttr "MaterialHarnessBloomFuzz.ocr" "MaterialHarnessBloomTuft1.i1";
connectAttr "MaterialHarnessBloomFilament.ocr" "MaterialHarnessBloomTuft2.i1";
connectAttr "MaterialHarnessBloomBunches0.o" "MaterialHarnessBloomBunches.i1[0]"
		;
connectAttr "MaterialHarnessBloomBunches1.o" "MaterialHarnessBloomBunches.i1[1]"
		;
connectAttr "MaterialHarnessBloomBunches2.o" "MaterialHarnessBloomBunches.i1[2]"
		;
connectAttr "MaterialHarnessBloomIsland.o1" "MaterialHarnessBloomBunches0.i1";
connectAttr "MaterialHarnessBloomFilament.ocr" "MaterialHarnessBloomBunches1.i1"
		;
connectAttr "MaterialHarnessBloomFinalTooth.ocr" "MaterialHarnessBloomBunches2.i1"
		;
connectAttr "MaterialHarnessBloomSpots0.o" "MaterialHarnessBloomSpots.i1[0]";
connectAttr "MaterialHarnessBloomSpots1.o" "MaterialHarnessBloomSpots.i1[1]";
connectAttr "MaterialHarnessBloomSpots2.o" "MaterialHarnessBloomSpots.i1[2]";
connectAttr "MaterialHarnessBloomFinalTooth.ocr" "MaterialHarnessBloomSpots0.i1"
		;
connectAttr "MaterialHarnessBloomSupportTooth.ocr" "MaterialHarnessBloomSpots1.i1"
		;
connectAttr "MaterialHarnessBloomFilament.ocr" "MaterialHarnessBloomSpots2.i1";
connectAttr "MaterialHarnessBloomVariegation0.o" "MaterialHarnessBloomVariegation.i1[0]"
		;
connectAttr "MaterialHarnessBloomVariegation1.o" "MaterialHarnessBloomVariegation.i1[1]"
		;
connectAttr "MaterialHarnessBloomVariegation2.o" "MaterialHarnessBloomVariegation.i1[2]"
		;
connectAttr "MaterialHarnessBloomVariegation3.o" "MaterialHarnessBloomVariegation.i1[3]"
		;
connectAttr "MaterialHarnessBloomColony.ocr" "MaterialHarnessBloomVariegation0.i1"
		;
connectAttr "MaterialHarnessBloomColourCloud.ocr" "MaterialHarnessBloomVariegation1.i1"
		;
connectAttr "MaterialHarnessBloomFilament.ocr" "MaterialHarnessBloomVariegation2.i1"
		;
connectAttr "MaterialHarnessBloomSupportTooth.ocr" "MaterialHarnessBloomVariegation3.i1"
		;
connectAttr "MaterialHarnessBloomFeather.o1" "MaterialHarnessBloomAdhering.i1";
connectAttr "MaterialHarnessBloomTuft.o1" "MaterialHarnessBloomAdhering.i2";
connectAttr "MaterialHarnessBloomAdhering.o" "MaterialHarnessBloomOccupiedLimit.ipr"
		;
connectAttr "MaterialHarnessBloomOccupiedLimit.opr" "MaterialHarnessBloomOccupied.v"
		;
connectAttr "MaterialHarnessBloomVariegation.o1" "MaterialHarnessBloomColourInputLimit.ipr"
		;
connectAttr "MaterialHarnessBloomBunches.o1" "MaterialHarnessBloomReliefInputLimit.ipr"
		;
connectAttr "MaterialHarnessBloomSpots.o1" "MaterialHarnessBloomFinishInputLimit.ipr"
		;
connectAttr "MaterialHarnessBloomColourInputLimit.opr" "MaterialHarnessBloomBody.v"
		;
connectAttr "MaterialHarnessBloomFinishInputLimit.opr" "MaterialHarnessBloomFinish.v"
		;
connectAttr "MaterialHarnessBloomReliefInputLimit.opr" "MaterialHarnessBloomFieldSection.v"
		;
connectAttr "MaterialHarnessBloomBody.oc" "MaterialHarnessBloom.base_color";
connectAttr "MaterialHarnessBloomFinish.ocr" "MaterialHarnessBloom.specular_roughness"
		;
connectAttr "MaterialHarnessBloomImpression.o" "MaterialHarnessBloom.n";
connectAttr "MaterialHarnessBloomBody.oc" "MaterialHarnessBloom.subsurface_color"
		;
connectAttr "MaterialHarnessBloomOccupied.oc" "MaterialHarnessBloom.opacity";
connectAttr "MaterialHarnessBloomFieldSection.ocr" "MaterialHarnessBloomImpression.bv"
		;
connectAttr "MaterialHarnessBloom.out" "MaterialHarnessBloomCasting.ss";
connectAttr "MaterialHarnessBloomCouponShape.iog" "MaterialHarnessBloomCasting.dsm"
		 -na;
connectAttr "MaterialHarnessBloomCasting.msg" "materialInfo10.sg";
connectAttr "polyCube10.out" "polyBevel10.ip";
connectAttr "MaterialHarnessBloomCouponShape.wm" "polyBevel10.mp";
connectAttr "MaterialHarnessBloomFieldSection.ocr" "MaterialHarnessBloomRead.i1x"
		;
connectAttr "MaterialHarnessBloomFinish.ocr" "MaterialHarnessBloomRead.i1y";
connectAttr "MaterialHarnessBloomOccupied.ocr" "MaterialHarnessBloomRead.i1z";
connectAttr "MaterialHarnessSpewBreadthFrame.o" "MaterialHarnessSpewBreadth.uv";
connectAttr "MaterialHarnessSpewBreadthFrame.ofs" "MaterialHarnessSpewBreadth.fs"
		;
connectAttr "MaterialHarnessSpewLengthFrame.o" "MaterialHarnessSpewLength.uv";
connectAttr "MaterialHarnessSpewLengthFrame.ofs" "MaterialHarnessSpewLength.fs";
connectAttr "MaterialHarnessSpewColourCloudMatrix.o" "MaterialHarnessSpewColourCloud.uv"
		;
connectAttr "MaterialHarnessSpewColourCloudMatrix.ofs" "MaterialHarnessSpewColourCloud.fs"
		;
connectAttr "MaterialHarnessSpewVelourMatrix.o" "MaterialHarnessSpewVelour.uv";
connectAttr "MaterialHarnessSpewVelourMatrix.ofs" "MaterialHarnessSpewVelour.fs"
		;
connectAttr "MaterialHarnessSpewFinalToothMatrix.o" "MaterialHarnessSpewFinalTooth.uv"
		;
connectAttr "MaterialHarnessSpewFinalToothMatrix.ofs" "MaterialHarnessSpewFinalTooth.fs"
		;
connectAttr "MaterialHarnessSpewFold0.o" "MaterialHarnessSpewFold.i1[0]";
connectAttr "MaterialHarnessSpewFold1.o" "MaterialHarnessSpewFold.i1[1]";
connectAttr "MaterialHarnessSpewFold2.o" "MaterialHarnessSpewFold.i1[2]";
connectAttr "MaterialHarnessSpewBreadth.ocr" "MaterialHarnessSpewFold0.i1";
connectAttr "MaterialHarnessSpewColourCloud.ocr" "MaterialHarnessSpewFold1.i1";
connectAttr "MaterialHarnessSpewVelour.ocr" "MaterialHarnessSpewFold2.i1";
connectAttr "MaterialHarnessSpewIrregularPatchX0.o" "MaterialHarnessSpewIrregularPatchX.i1[0]"
		;
connectAttr "MaterialHarnessSpewIrregularPatchX1.o" "MaterialHarnessSpewIrregularPatchX.i1[1]"
		;
connectAttr "MaterialHarnessSpewFold.o1" "MaterialHarnessSpewIrregularPatchX0.i1"
		;
connectAttr "MaterialHarnessSpewLength.ocr" "MaterialHarnessSpewIrregularPatchX1.i1"
		;
connectAttr "MaterialHarnessSpewIrregularPatchY0.o" "MaterialHarnessSpewIrregularPatchY.i1[0]"
		;
connectAttr "MaterialHarnessSpewIrregularPatchY1.o" "MaterialHarnessSpewIrregularPatchY.i1[1]"
		;
connectAttr "MaterialHarnessSpewFold.o1" "MaterialHarnessSpewIrregularPatchY0.i1"
		;
connectAttr "MaterialHarnessSpewLength.ocr" "MaterialHarnessSpewIrregularPatchY1.i1"
		;
connectAttr "MaterialHarnessSpewIrregularPatchX.o1" "MaterialHarnessSpewIrregularPatchUU.i1"
		;
connectAttr "MaterialHarnessSpewIrregularPatchX.o1" "MaterialHarnessSpewIrregularPatchUU.i2"
		;
connectAttr "MaterialHarnessSpewIrregularPatchY.o1" "MaterialHarnessSpewIrregularPatchVV.i1"
		;
connectAttr "MaterialHarnessSpewIrregularPatchY.o1" "MaterialHarnessSpewIrregularPatchVV.i2"
		;
connectAttr "MaterialHarnessSpewIrregularPatchRadius0.o" "MaterialHarnessSpewIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialHarnessSpewIrregularPatchRadius1.o" "MaterialHarnessSpewIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialHarnessSpewIrregularPatchUU.o" "MaterialHarnessSpewIrregularPatchRadius0.i1"
		;
connectAttr "MaterialHarnessSpewIrregularPatchVV.o" "MaterialHarnessSpewIrregularPatchRadius1.i1"
		;
connectAttr "MaterialHarnessSpewFeather0.o" "MaterialHarnessSpewFeather.i1[0]";
connectAttr "MaterialHarnessSpewFeather1.o" "MaterialHarnessSpewFeather.i1[1]";
connectAttr "MaterialHarnessSpewFeather2.o" "MaterialHarnessSpewFeather.i1[2]";
connectAttr "MaterialHarnessSpewFeather3.o" "MaterialHarnessSpewFeather.i1[3]";
connectAttr "MaterialHarnessSpewIrregularPatchRadius.o1" "MaterialHarnessSpewFeather0.i1"
		;
connectAttr "MaterialHarnessSpewVelour.ocr" "MaterialHarnessSpewFeather1.i1";
connectAttr "MaterialHarnessSpewColourCloud.ocr" "MaterialHarnessSpewFeather2.i1"
		;
connectAttr "MaterialHarnessSpewFinalTooth.ocr" "MaterialHarnessSpewFeather3.i1"
		;
connectAttr "MaterialHarnessSpewFuzzMatrix.o" "MaterialHarnessSpewFuzz.uv";
connectAttr "MaterialHarnessSpewFuzzMatrix.ofs" "MaterialHarnessSpewFuzz.fs";
connectAttr "MaterialHarnessSpewColonyMatrix.o" "MaterialHarnessSpewColony.uv";
connectAttr "MaterialHarnessSpewColonyMatrix.ofs" "MaterialHarnessSpewColony.fs"
		;
connectAttr "MaterialHarnessSpewSupportToothMatrix.o" "MaterialHarnessSpewSupportTooth.uv"
		;
connectAttr "MaterialHarnessSpewSupportToothMatrix.ofs" "MaterialHarnessSpewSupportTooth.fs"
		;
connectAttr "MaterialHarnessSpewCaught0.o" "MaterialHarnessSpewCaught.i1[0]";
connectAttr "MaterialHarnessSpewCaught1.o" "MaterialHarnessSpewCaught.i1[1]";
connectAttr "MaterialHarnessSpewCaught2.o" "MaterialHarnessSpewCaught.i1[2]";
connectAttr "MaterialHarnessSpewColourCloud.ocr" "MaterialHarnessSpewCaught0.i1"
		;
connectAttr "MaterialHarnessSpewSupportTooth.ocr" "MaterialHarnessSpewCaught1.i1"
		;
connectAttr "MaterialHarnessSpewFinalTooth.ocr" "MaterialHarnessSpewCaught2.i1";
connectAttr "MaterialHarnessSpewIsland0.o" "MaterialHarnessSpewIsland.i1[0]";
connectAttr "MaterialHarnessSpewIsland1.o" "MaterialHarnessSpewIsland.i1[1]";
connectAttr "MaterialHarnessSpewIsland2.o" "MaterialHarnessSpewIsland.i1[2]";
connectAttr "MaterialHarnessSpewColony.ocr" "MaterialHarnessSpewIsland0.i1";
connectAttr "MaterialHarnessSpewVelour.ocr" "MaterialHarnessSpewIsland1.i1";
connectAttr "MaterialHarnessSpewCaught.o1" "MaterialHarnessSpewIsland2.i1";
connectAttr "MaterialHarnessSpewScalesMatrix.o" "MaterialHarnessSpewScales.uv";
connectAttr "MaterialHarnessSpewScalesMatrix.ofs" "MaterialHarnessSpewScales.fs"
		;
connectAttr "MaterialHarnessSpewCrystal0.o" "MaterialHarnessSpewCrystal.i1[0]";
connectAttr "MaterialHarnessSpewCrystal1.o" "MaterialHarnessSpewCrystal.i1[1]";
connectAttr "MaterialHarnessSpewCrystal2.o" "MaterialHarnessSpewCrystal.i1[2]";
connectAttr "MaterialHarnessSpewScales.ocr" "MaterialHarnessSpewCrystal0.i1";
connectAttr "MaterialHarnessSpewColony.ocr" "MaterialHarnessSpewCrystal1.i1";
connectAttr "MaterialHarnessSpewSupportTooth.ocr" "MaterialHarnessSpewCrystal2.i1"
		;
connectAttr "MaterialHarnessSpewLipids0.o" "MaterialHarnessSpewLipids.i1[0]";
connectAttr "MaterialHarnessSpewLipids1.o" "MaterialHarnessSpewLipids.i1[1]";
connectAttr "MaterialHarnessSpewCrystal.o1" "MaterialHarnessSpewLipids0.i1";
connectAttr "MaterialHarnessSpewFuzz.ocr" "MaterialHarnessSpewLipids1.i1";
connectAttr "MaterialHarnessSpewDryCoat0.o" "MaterialHarnessSpewDryCoat.i1[0]";
connectAttr "MaterialHarnessSpewDryCoat1.o" "MaterialHarnessSpewDryCoat.i1[1]";
connectAttr "MaterialHarnessSpewSupportTooth.ocr" "MaterialHarnessSpewDryCoat0.i1"
		;
connectAttr "MaterialHarnessSpewScales.ocr" "MaterialHarnessSpewDryCoat1.i1";
connectAttr "MaterialHarnessSpewHaze0.o" "MaterialHarnessSpewHaze.i1[0]";
connectAttr "MaterialHarnessSpewHaze1.o" "MaterialHarnessSpewHaze.i1[1]";
connectAttr "MaterialHarnessSpewHaze2.o" "MaterialHarnessSpewHaze.i1[2]";
connectAttr "MaterialHarnessSpewCrystal.o1" "MaterialHarnessSpewHaze0.i1";
connectAttr "MaterialHarnessSpewColourCloud.ocr" "MaterialHarnessSpewHaze1.i1";
connectAttr "MaterialHarnessSpewFinalTooth.ocr" "MaterialHarnessSpewHaze2.i1";
connectAttr "MaterialHarnessSpewFeather.o1" "MaterialHarnessSpewAdhering.i1";
connectAttr "MaterialHarnessSpewCrystal.o1" "MaterialHarnessSpewAdhering.i2";
connectAttr "MaterialHarnessSpewAdhering.o" "MaterialHarnessSpewOccupiedLimit.ipr"
		;
connectAttr "MaterialHarnessSpewOccupiedLimit.opr" "MaterialHarnessSpewOccupied.v"
		;
connectAttr "MaterialHarnessSpewHaze.o1" "MaterialHarnessSpewColourInputLimit.ipr"
		;
connectAttr "MaterialHarnessSpewLipids.o1" "MaterialHarnessSpewReliefInputLimit.ipr"
		;
connectAttr "MaterialHarnessSpewDryCoat.o1" "MaterialHarnessSpewFinishInputLimit.ipr"
		;
connectAttr "MaterialHarnessSpewColourInputLimit.opr" "MaterialHarnessSpewBody.v"
		;
connectAttr "MaterialHarnessSpewFinishInputLimit.opr" "MaterialHarnessSpewFinish.v"
		;
connectAttr "MaterialHarnessSpewReliefInputLimit.opr" "MaterialHarnessSpewFieldSection.v"
		;
connectAttr "MaterialHarnessSpewBody.oc" "MaterialHarnessSpew.base_color";
connectAttr "MaterialHarnessSpewFinish.ocr" "MaterialHarnessSpew.specular_roughness"
		;
connectAttr "MaterialHarnessSpewImpression.o" "MaterialHarnessSpew.n";
connectAttr "MaterialHarnessSpewBody.oc" "MaterialHarnessSpew.subsurface_color";
connectAttr "MaterialHarnessSpewOccupied.oc" "MaterialHarnessSpew.opacity";
connectAttr "MaterialHarnessSpewFieldSection.ocr" "MaterialHarnessSpewImpression.bv"
		;
connectAttr "MaterialHarnessSpew.out" "MaterialHarnessSpewCasting.ss";
connectAttr "MaterialHarnessSpewCouponShape.iog" "MaterialHarnessSpewCasting.dsm"
		 -na;
connectAttr "MaterialHarnessSpewCasting.msg" "materialInfo11.sg";
connectAttr "polyCube11.out" "polyBevel11.ip";
connectAttr "MaterialHarnessSpewCouponShape.wm" "polyBevel11.mp";
connectAttr "MaterialHarnessSpewFieldSection.ocr" "MaterialHarnessSpewRead.i1x";
connectAttr "MaterialHarnessSpewFinish.ocr" "MaterialHarnessSpewRead.i1y";
connectAttr "MaterialHarnessSpewOccupied.ocr" "MaterialHarnessSpewRead.i1z";
connectAttr "MaterialBuffDotsBreadthFrame.o" "MaterialBuffDotsBreadth.uv";
connectAttr "MaterialBuffDotsBreadthFrame.ofs" "MaterialBuffDotsBreadth.fs";
connectAttr "MaterialBuffDotsLengthFrame.o" "MaterialBuffDotsLength.uv";
connectAttr "MaterialBuffDotsLengthFrame.ofs" "MaterialBuffDotsLength.fs";
connectAttr "MaterialBuffDotsColourCloudMatrix.o" "MaterialBuffDotsColourCloud.uv"
		;
connectAttr "MaterialBuffDotsColourCloudMatrix.ofs" "MaterialBuffDotsColourCloud.fs"
		;
connectAttr "MaterialBuffDotsVelourMatrix.o" "MaterialBuffDotsVelour.uv";
connectAttr "MaterialBuffDotsVelourMatrix.ofs" "MaterialBuffDotsVelour.fs";
connectAttr "MaterialBuffDotsFinalToothMatrix.o" "MaterialBuffDotsFinalTooth.uv"
		;
connectAttr "MaterialBuffDotsFinalToothMatrix.ofs" "MaterialBuffDotsFinalTooth.fs"
		;
connectAttr "MaterialBuffDotsFold0.o" "MaterialBuffDotsFold.i1[0]";
connectAttr "MaterialBuffDotsFold1.o" "MaterialBuffDotsFold.i1[1]";
connectAttr "MaterialBuffDotsFold2.o" "MaterialBuffDotsFold.i1[2]";
connectAttr "MaterialBuffDotsBreadth.ocr" "MaterialBuffDotsFold0.i1";
connectAttr "MaterialBuffDotsColourCloud.ocr" "MaterialBuffDotsFold1.i1";
connectAttr "MaterialBuffDotsVelour.ocr" "MaterialBuffDotsFold2.i1";
connectAttr "MaterialBuffDotsIrregularPatchX0.o" "MaterialBuffDotsIrregularPatchX.i1[0]"
		;
connectAttr "MaterialBuffDotsIrregularPatchX1.o" "MaterialBuffDotsIrregularPatchX.i1[1]"
		;
connectAttr "MaterialBuffDotsFold.o1" "MaterialBuffDotsIrregularPatchX0.i1";
connectAttr "MaterialBuffDotsLength.ocr" "MaterialBuffDotsIrregularPatchX1.i1";
connectAttr "MaterialBuffDotsIrregularPatchY0.o" "MaterialBuffDotsIrregularPatchY.i1[0]"
		;
connectAttr "MaterialBuffDotsIrregularPatchY1.o" "MaterialBuffDotsIrregularPatchY.i1[1]"
		;
connectAttr "MaterialBuffDotsFold.o1" "MaterialBuffDotsIrregularPatchY0.i1";
connectAttr "MaterialBuffDotsLength.ocr" "MaterialBuffDotsIrregularPatchY1.i1";
connectAttr "MaterialBuffDotsIrregularPatchX.o1" "MaterialBuffDotsIrregularPatchUU.i1"
		;
connectAttr "MaterialBuffDotsIrregularPatchX.o1" "MaterialBuffDotsIrregularPatchUU.i2"
		;
connectAttr "MaterialBuffDotsIrregularPatchY.o1" "MaterialBuffDotsIrregularPatchVV.i1"
		;
connectAttr "MaterialBuffDotsIrregularPatchY.o1" "MaterialBuffDotsIrregularPatchVV.i2"
		;
connectAttr "MaterialBuffDotsIrregularPatchRadius0.o" "MaterialBuffDotsIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialBuffDotsIrregularPatchRadius1.o" "MaterialBuffDotsIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialBuffDotsIrregularPatchUU.o" "MaterialBuffDotsIrregularPatchRadius0.i1"
		;
connectAttr "MaterialBuffDotsIrregularPatchVV.o" "MaterialBuffDotsIrregularPatchRadius1.i1"
		;
connectAttr "MaterialBuffDotsFeather0.o" "MaterialBuffDotsFeather.i1[0]";
connectAttr "MaterialBuffDotsFeather1.o" "MaterialBuffDotsFeather.i1[1]";
connectAttr "MaterialBuffDotsFeather2.o" "MaterialBuffDotsFeather.i1[2]";
connectAttr "MaterialBuffDotsFeather3.o" "MaterialBuffDotsFeather.i1[3]";
connectAttr "MaterialBuffDotsIrregularPatchRadius.o1" "MaterialBuffDotsFeather0.i1"
		;
connectAttr "MaterialBuffDotsVelour.ocr" "MaterialBuffDotsFeather1.i1";
connectAttr "MaterialBuffDotsColourCloud.ocr" "MaterialBuffDotsFeather2.i1";
connectAttr "MaterialBuffDotsFinalTooth.ocr" "MaterialBuffDotsFeather3.i1";
connectAttr "MaterialBuffDotsFuzzMatrix.o" "MaterialBuffDotsFuzz.uv";
connectAttr "MaterialBuffDotsFuzzMatrix.ofs" "MaterialBuffDotsFuzz.fs";
connectAttr "MaterialBuffDotsColonyMatrix.o" "MaterialBuffDotsColony.uv";
connectAttr "MaterialBuffDotsColonyMatrix.ofs" "MaterialBuffDotsColony.fs";
connectAttr "MaterialBuffDotsSupportToothMatrix.o" "MaterialBuffDotsSupportTooth.uv"
		;
connectAttr "MaterialBuffDotsSupportToothMatrix.ofs" "MaterialBuffDotsSupportTooth.fs"
		;
connectAttr "MaterialBuffDotsCaught0.o" "MaterialBuffDotsCaught.i1[0]";
connectAttr "MaterialBuffDotsCaught1.o" "MaterialBuffDotsCaught.i1[1]";
connectAttr "MaterialBuffDotsCaught2.o" "MaterialBuffDotsCaught.i1[2]";
connectAttr "MaterialBuffDotsColourCloud.ocr" "MaterialBuffDotsCaught0.i1";
connectAttr "MaterialBuffDotsSupportTooth.ocr" "MaterialBuffDotsCaught1.i1";
connectAttr "MaterialBuffDotsFinalTooth.ocr" "MaterialBuffDotsCaught2.i1";
connectAttr "MaterialBuffDotsIsland0.o" "MaterialBuffDotsIsland.i1[0]";
connectAttr "MaterialBuffDotsIsland1.o" "MaterialBuffDotsIsland.i1[1]";
connectAttr "MaterialBuffDotsIsland2.o" "MaterialBuffDotsIsland.i1[2]";
connectAttr "MaterialBuffDotsColony.ocr" "MaterialBuffDotsIsland0.i1";
connectAttr "MaterialBuffDotsVelour.ocr" "MaterialBuffDotsIsland1.i1";
connectAttr "MaterialBuffDotsCaught.o1" "MaterialBuffDotsIsland2.i1";
connectAttr "MaterialBuffDotsFilamentMatrix.o" "MaterialBuffDotsFilament.uv";
connectAttr "MaterialBuffDotsFilamentMatrix.ofs" "MaterialBuffDotsFilament.fs";
connectAttr "MaterialBuffDotsTuft0.o" "MaterialBuffDotsTuft.i1[0]";
connectAttr "MaterialBuffDotsTuft1.o" "MaterialBuffDotsTuft.i1[1]";
connectAttr "MaterialBuffDotsTuft2.o" "MaterialBuffDotsTuft.i1[2]";
connectAttr "MaterialBuffDotsIsland.o1" "MaterialBuffDotsTuft0.i1";
connectAttr "MaterialBuffDotsFuzz.ocr" "MaterialBuffDotsTuft1.i1";
connectAttr "MaterialBuffDotsFilament.ocr" "MaterialBuffDotsTuft2.i1";
connectAttr "MaterialBuffDotsBunches0.o" "MaterialBuffDotsBunches.i1[0]";
connectAttr "MaterialBuffDotsBunches1.o" "MaterialBuffDotsBunches.i1[1]";
connectAttr "MaterialBuffDotsBunches2.o" "MaterialBuffDotsBunches.i1[2]";
connectAttr "MaterialBuffDotsIsland.o1" "MaterialBuffDotsBunches0.i1";
connectAttr "MaterialBuffDotsFilament.ocr" "MaterialBuffDotsBunches1.i1";
connectAttr "MaterialBuffDotsFinalTooth.ocr" "MaterialBuffDotsBunches2.i1";
connectAttr "MaterialBuffDotsSpots0.o" "MaterialBuffDotsSpots.i1[0]";
connectAttr "MaterialBuffDotsSpots1.o" "MaterialBuffDotsSpots.i1[1]";
connectAttr "MaterialBuffDotsSpots2.o" "MaterialBuffDotsSpots.i1[2]";
connectAttr "MaterialBuffDotsFinalTooth.ocr" "MaterialBuffDotsSpots0.i1";
connectAttr "MaterialBuffDotsSupportTooth.ocr" "MaterialBuffDotsSpots1.i1";
connectAttr "MaterialBuffDotsFilament.ocr" "MaterialBuffDotsSpots2.i1";
connectAttr "MaterialBuffDotsVariegation0.o" "MaterialBuffDotsVariegation.i1[0]"
		;
connectAttr "MaterialBuffDotsVariegation1.o" "MaterialBuffDotsVariegation.i1[1]"
		;
connectAttr "MaterialBuffDotsVariegation2.o" "MaterialBuffDotsVariegation.i1[2]"
		;
connectAttr "MaterialBuffDotsVariegation3.o" "MaterialBuffDotsVariegation.i1[3]"
		;
connectAttr "MaterialBuffDotsColony.ocr" "MaterialBuffDotsVariegation0.i1";
connectAttr "MaterialBuffDotsColourCloud.ocr" "MaterialBuffDotsVariegation1.i1";
connectAttr "MaterialBuffDotsFilament.ocr" "MaterialBuffDotsVariegation2.i1";
connectAttr "MaterialBuffDotsSupportTooth.ocr" "MaterialBuffDotsVariegation3.i1"
		;
connectAttr "MaterialBuffDotsFeather.o1" "MaterialBuffDotsAdhering.i1";
connectAttr "MaterialBuffDotsTuft.o1" "MaterialBuffDotsAdhering.i2";
connectAttr "MaterialBuffDotsAdhering.o" "MaterialBuffDotsOccupiedLimit.ipr";
connectAttr "MaterialBuffDotsOccupiedLimit.opr" "MaterialBuffDotsOccupied.v";
connectAttr "MaterialBuffDotsVariegation.o1" "MaterialBuffDotsColourInputLimit.ipr"
		;
connectAttr "MaterialBuffDotsBunches.o1" "MaterialBuffDotsReliefInputLimit.ipr";
connectAttr "MaterialBuffDotsSpots.o1" "MaterialBuffDotsFinishInputLimit.ipr";
connectAttr "MaterialBuffDotsColourInputLimit.opr" "MaterialBuffDotsBody.v";
connectAttr "MaterialBuffDotsFinishInputLimit.opr" "MaterialBuffDotsFinish.v";
connectAttr "MaterialBuffDotsReliefInputLimit.opr" "MaterialBuffDotsFieldSection.v"
		;
connectAttr "MaterialBuffDotsBody.oc" "MaterialBuffDots.base_color";
connectAttr "MaterialBuffDotsFinish.ocr" "MaterialBuffDots.specular_roughness";
connectAttr "MaterialBuffDotsImpression.o" "MaterialBuffDots.n";
connectAttr "MaterialBuffDotsBody.oc" "MaterialBuffDots.subsurface_color";
connectAttr "MaterialBuffDotsOccupied.oc" "MaterialBuffDots.opacity";
connectAttr "MaterialBuffDotsFieldSection.ocr" "MaterialBuffDotsImpression.bv";
connectAttr "MaterialBuffDots.out" "MaterialBuffDotsCasting.ss";
connectAttr "MaterialBuffDotsCouponShape.iog" "MaterialBuffDotsCasting.dsm" -na;
connectAttr "MaterialBuffDotsCasting.msg" "materialInfo12.sg";
connectAttr "polyCube12.out" "polyBevel12.ip";
connectAttr "MaterialBuffDotsCouponShape.wm" "polyBevel12.mp";
connectAttr "MaterialBuffDotsFieldSection.ocr" "MaterialBuffDotsRead.i1x";
connectAttr "MaterialBuffDotsFinish.ocr" "MaterialBuffDotsRead.i1y";
connectAttr "MaterialBuffDotsOccupied.ocr" "MaterialBuffDotsRead.i1z";
connectAttr "MaterialEndpaperStainBreadthFrame.o" "MaterialEndpaperStainBreadth.uv"
		;
connectAttr "MaterialEndpaperStainBreadthFrame.ofs" "MaterialEndpaperStainBreadth.fs"
		;
connectAttr "MaterialEndpaperStainLengthFrame.o" "MaterialEndpaperStainLength.uv"
		;
connectAttr "MaterialEndpaperStainLengthFrame.ofs" "MaterialEndpaperStainLength.fs"
		;
connectAttr "MaterialEndpaperStainColourCloudMatrix.o" "MaterialEndpaperStainColourCloud.uv"
		;
connectAttr "MaterialEndpaperStainColourCloudMatrix.ofs" "MaterialEndpaperStainColourCloud.fs"
		;
connectAttr "MaterialEndpaperStainVelourMatrix.o" "MaterialEndpaperStainVelour.uv"
		;
connectAttr "MaterialEndpaperStainVelourMatrix.ofs" "MaterialEndpaperStainVelour.fs"
		;
connectAttr "MaterialEndpaperStainFinalToothMatrix.o" "MaterialEndpaperStainFinalTooth.uv"
		;
connectAttr "MaterialEndpaperStainFinalToothMatrix.ofs" "MaterialEndpaperStainFinalTooth.fs"
		;
connectAttr "MaterialEndpaperStainFold0.o" "MaterialEndpaperStainFold.i1[0]";
connectAttr "MaterialEndpaperStainFold1.o" "MaterialEndpaperStainFold.i1[1]";
connectAttr "MaterialEndpaperStainFold2.o" "MaterialEndpaperStainFold.i1[2]";
connectAttr "MaterialEndpaperStainBreadth.ocr" "MaterialEndpaperStainFold0.i1";
connectAttr "MaterialEndpaperStainColourCloud.ocr" "MaterialEndpaperStainFold1.i1"
		;
connectAttr "MaterialEndpaperStainVelour.ocr" "MaterialEndpaperStainFold2.i1";
connectAttr "MaterialEndpaperStainIrregularPatchX0.o" "MaterialEndpaperStainIrregularPatchX.i1[0]"
		;
connectAttr "MaterialEndpaperStainIrregularPatchX1.o" "MaterialEndpaperStainIrregularPatchX.i1[1]"
		;
connectAttr "MaterialEndpaperStainFold.o1" "MaterialEndpaperStainIrregularPatchX0.i1"
		;
connectAttr "MaterialEndpaperStainLength.ocr" "MaterialEndpaperStainIrregularPatchX1.i1"
		;
connectAttr "MaterialEndpaperStainIrregularPatchY0.o" "MaterialEndpaperStainIrregularPatchY.i1[0]"
		;
connectAttr "MaterialEndpaperStainIrregularPatchY1.o" "MaterialEndpaperStainIrregularPatchY.i1[1]"
		;
connectAttr "MaterialEndpaperStainFold.o1" "MaterialEndpaperStainIrregularPatchY0.i1"
		;
connectAttr "MaterialEndpaperStainLength.ocr" "MaterialEndpaperStainIrregularPatchY1.i1"
		;
connectAttr "MaterialEndpaperStainIrregularPatchX.o1" "MaterialEndpaperStainIrregularPatchUU.i1"
		;
connectAttr "MaterialEndpaperStainIrregularPatchX.o1" "MaterialEndpaperStainIrregularPatchUU.i2"
		;
connectAttr "MaterialEndpaperStainIrregularPatchY.o1" "MaterialEndpaperStainIrregularPatchVV.i1"
		;
connectAttr "MaterialEndpaperStainIrregularPatchY.o1" "MaterialEndpaperStainIrregularPatchVV.i2"
		;
connectAttr "MaterialEndpaperStainIrregularPatchRadius0.o" "MaterialEndpaperStainIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialEndpaperStainIrregularPatchRadius1.o" "MaterialEndpaperStainIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialEndpaperStainIrregularPatchUU.o" "MaterialEndpaperStainIrregularPatchRadius0.i1"
		;
connectAttr "MaterialEndpaperStainIrregularPatchVV.o" "MaterialEndpaperStainIrregularPatchRadius1.i1"
		;
connectAttr "MaterialEndpaperStainFeather0.o" "MaterialEndpaperStainFeather.i1[0]"
		;
connectAttr "MaterialEndpaperStainFeather1.o" "MaterialEndpaperStainFeather.i1[1]"
		;
connectAttr "MaterialEndpaperStainFeather2.o" "MaterialEndpaperStainFeather.i1[2]"
		;
connectAttr "MaterialEndpaperStainFeather3.o" "MaterialEndpaperStainFeather.i1[3]"
		;
connectAttr "MaterialEndpaperStainIrregularPatchRadius.o1" "MaterialEndpaperStainFeather0.i1"
		;
connectAttr "MaterialEndpaperStainVelour.ocr" "MaterialEndpaperStainFeather1.i1"
		;
connectAttr "MaterialEndpaperStainColourCloud.ocr" "MaterialEndpaperStainFeather2.i1"
		;
connectAttr "MaterialEndpaperStainFinalTooth.ocr" "MaterialEndpaperStainFeather3.i1"
		;
connectAttr "MaterialEndpaperStainFuzzMatrix.o" "MaterialEndpaperStainFuzz.uv";
connectAttr "MaterialEndpaperStainFuzzMatrix.ofs" "MaterialEndpaperStainFuzz.fs"
		;
connectAttr "MaterialEndpaperStainColonyMatrix.o" "MaterialEndpaperStainColony.uv"
		;
connectAttr "MaterialEndpaperStainColonyMatrix.ofs" "MaterialEndpaperStainColony.fs"
		;
connectAttr "MaterialEndpaperStainSupportToothMatrix.o" "MaterialEndpaperStainSupportTooth.uv"
		;
connectAttr "MaterialEndpaperStainSupportToothMatrix.ofs" "MaterialEndpaperStainSupportTooth.fs"
		;
connectAttr "MaterialEndpaperStainCaught0.o" "MaterialEndpaperStainCaught.i1[0]"
		;
connectAttr "MaterialEndpaperStainCaught1.o" "MaterialEndpaperStainCaught.i1[1]"
		;
connectAttr "MaterialEndpaperStainCaught2.o" "MaterialEndpaperStainCaught.i1[2]"
		;
connectAttr "MaterialEndpaperStainColourCloud.ocr" "MaterialEndpaperStainCaught0.i1"
		;
connectAttr "MaterialEndpaperStainSupportTooth.ocr" "MaterialEndpaperStainCaught1.i1"
		;
connectAttr "MaterialEndpaperStainFinalTooth.ocr" "MaterialEndpaperStainCaught2.i1"
		;
connectAttr "MaterialEndpaperStainIsland0.o" "MaterialEndpaperStainIsland.i1[0]"
		;
connectAttr "MaterialEndpaperStainIsland1.o" "MaterialEndpaperStainIsland.i1[1]"
		;
connectAttr "MaterialEndpaperStainIsland2.o" "MaterialEndpaperStainIsland.i1[2]"
		;
connectAttr "MaterialEndpaperStainColony.ocr" "MaterialEndpaperStainIsland0.i1";
connectAttr "MaterialEndpaperStainVelour.ocr" "MaterialEndpaperStainIsland1.i1";
connectAttr "MaterialEndpaperStainCaught.o1" "MaterialEndpaperStainIsland2.i1";
connectAttr "MaterialEndpaperStainRust0.o" "MaterialEndpaperStainRust.i1[0]";
connectAttr "MaterialEndpaperStainRust1.o" "MaterialEndpaperStainRust.i1[1]";
connectAttr "MaterialEndpaperStainRust2.o" "MaterialEndpaperStainRust.i1[2]";
connectAttr "MaterialEndpaperStainColony.ocr" "MaterialEndpaperStainRust0.i1";
connectAttr "MaterialEndpaperStainVelour.ocr" "MaterialEndpaperStainRust1.i1";
connectAttr "MaterialEndpaperStainCaught.o1" "MaterialEndpaperStainRust2.i1";
connectAttr "MaterialEndpaperStainPaper0.o" "MaterialEndpaperStainPaper.i1[0]";
connectAttr "MaterialEndpaperStainPaper1.o" "MaterialEndpaperStainPaper.i1[1]";
connectAttr "MaterialEndpaperStainSupportTooth.ocr" "MaterialEndpaperStainPaper0.i1"
		;
connectAttr "MaterialEndpaperStainFuzz.ocr" "MaterialEndpaperStainPaper1.i1";
connectAttr "MaterialEndpaperStainSize0.o" "MaterialEndpaperStainSize.i1[0]";
connectAttr "MaterialEndpaperStainSize1.o" "MaterialEndpaperStainSize.i1[1]";
connectAttr "MaterialEndpaperStainSupportTooth.ocr" "MaterialEndpaperStainSize0.i1"
		;
connectAttr "MaterialEndpaperStainVelour.ocr" "MaterialEndpaperStainSize1.i1";
connectAttr "MaterialEndpaperStainHalos0.o" "MaterialEndpaperStainHalos.i1[0]";
connectAttr "MaterialEndpaperStainHalos1.o" "MaterialEndpaperStainHalos.i1[1]";
connectAttr "MaterialEndpaperStainHalos2.o" "MaterialEndpaperStainHalos.i1[2]";
connectAttr "MaterialEndpaperStainColony.ocr" "MaterialEndpaperStainHalos0.i1";
connectAttr "MaterialEndpaperStainVelour.ocr" "MaterialEndpaperStainHalos1.i1";
connectAttr "MaterialEndpaperStainColourCloud.ocr" "MaterialEndpaperStainHalos2.i1"
		;
connectAttr "MaterialEndpaperStainFeather.o1" "MaterialEndpaperStainAdhering.i1"
		;
connectAttr "MaterialEndpaperStainRust.o1" "MaterialEndpaperStainAdhering.i2";
connectAttr "MaterialEndpaperStainAdhering.o" "MaterialEndpaperStainOccupiedLimit.ipr"
		;
connectAttr "MaterialEndpaperStainOccupiedLimit.opr" "MaterialEndpaperStainOccupied.v"
		;
connectAttr "MaterialEndpaperStainHalos.o1" "MaterialEndpaperStainColourInputLimit.ipr"
		;
connectAttr "MaterialEndpaperStainPaper.o1" "MaterialEndpaperStainReliefInputLimit.ipr"
		;
connectAttr "MaterialEndpaperStainSize.o1" "MaterialEndpaperStainFinishInputLimit.ipr"
		;
connectAttr "MaterialEndpaperStainColourInputLimit.opr" "MaterialEndpaperStainBody.v"
		;
connectAttr "MaterialEndpaperStainFinishInputLimit.opr" "MaterialEndpaperStainFinish.v"
		;
connectAttr "MaterialEndpaperStainReliefInputLimit.opr" "MaterialEndpaperStainFieldSection.v"
		;
connectAttr "MaterialEndpaperStainBody.oc" "MaterialEndpaperStain.base_color";
connectAttr "MaterialEndpaperStainFinish.ocr" "MaterialEndpaperStain.specular_roughness"
		;
connectAttr "MaterialEndpaperStainImpression.o" "MaterialEndpaperStain.n";
connectAttr "MaterialEndpaperStainBody.oc" "MaterialEndpaperStain.subsurface_color"
		;
connectAttr "MaterialEndpaperStainOccupied.oc" "MaterialEndpaperStain.opacity";
connectAttr "MaterialEndpaperStainFieldSection.ocr" "MaterialEndpaperStainImpression.bv"
		;
connectAttr "MaterialEndpaperStain.out" "MaterialEndpaperStainCasting.ss";
connectAttr "MaterialEndpaperStainCouponShape.iog" "MaterialEndpaperStainCasting.dsm"
		 -na;
connectAttr "MaterialEndpaperStainCasting.msg" "materialInfo13.sg";
connectAttr "polyCube13.out" "polyBevel13.ip";
connectAttr "MaterialEndpaperStainCouponShape.wm" "polyBevel13.mp";
connectAttr "MaterialEndpaperStainFieldSection.ocr" "MaterialEndpaperStainRead.i1x"
		;
connectAttr "MaterialEndpaperStainFinish.ocr" "MaterialEndpaperStainRead.i1y";
connectAttr "MaterialEndpaperStainOccupied.ocr" "MaterialEndpaperStainRead.i1z";
connectAttr "MaterialScripFleckBreadthFrame.o" "MaterialScripFleckBreadth.uv";
connectAttr "MaterialScripFleckBreadthFrame.ofs" "MaterialScripFleckBreadth.fs";
connectAttr "MaterialScripFleckLengthFrame.o" "MaterialScripFleckLength.uv";
connectAttr "MaterialScripFleckLengthFrame.ofs" "MaterialScripFleckLength.fs";
connectAttr "MaterialScripFleckColourCloudMatrix.o" "MaterialScripFleckColourCloud.uv"
		;
connectAttr "MaterialScripFleckColourCloudMatrix.ofs" "MaterialScripFleckColourCloud.fs"
		;
connectAttr "MaterialScripFleckVelourMatrix.o" "MaterialScripFleckVelour.uv";
connectAttr "MaterialScripFleckVelourMatrix.ofs" "MaterialScripFleckVelour.fs";
connectAttr "MaterialScripFleckFinalToothMatrix.o" "MaterialScripFleckFinalTooth.uv"
		;
connectAttr "MaterialScripFleckFinalToothMatrix.ofs" "MaterialScripFleckFinalTooth.fs"
		;
connectAttr "MaterialScripFleckFold0.o" "MaterialScripFleckFold.i1[0]";
connectAttr "MaterialScripFleckFold1.o" "MaterialScripFleckFold.i1[1]";
connectAttr "MaterialScripFleckFold2.o" "MaterialScripFleckFold.i1[2]";
connectAttr "MaterialScripFleckBreadth.ocr" "MaterialScripFleckFold0.i1";
connectAttr "MaterialScripFleckColourCloud.ocr" "MaterialScripFleckFold1.i1";
connectAttr "MaterialScripFleckVelour.ocr" "MaterialScripFleckFold2.i1";
connectAttr "MaterialScripFleckIrregularPatchX0.o" "MaterialScripFleckIrregularPatchX.i1[0]"
		;
connectAttr "MaterialScripFleckIrregularPatchX1.o" "MaterialScripFleckIrregularPatchX.i1[1]"
		;
connectAttr "MaterialScripFleckFold.o1" "MaterialScripFleckIrregularPatchX0.i1";
connectAttr "MaterialScripFleckLength.ocr" "MaterialScripFleckIrregularPatchX1.i1"
		;
connectAttr "MaterialScripFleckIrregularPatchY0.o" "MaterialScripFleckIrregularPatchY.i1[0]"
		;
connectAttr "MaterialScripFleckIrregularPatchY1.o" "MaterialScripFleckIrregularPatchY.i1[1]"
		;
connectAttr "MaterialScripFleckFold.o1" "MaterialScripFleckIrregularPatchY0.i1";
connectAttr "MaterialScripFleckLength.ocr" "MaterialScripFleckIrregularPatchY1.i1"
		;
connectAttr "MaterialScripFleckIrregularPatchX.o1" "MaterialScripFleckIrregularPatchUU.i1"
		;
connectAttr "MaterialScripFleckIrregularPatchX.o1" "MaterialScripFleckIrregularPatchUU.i2"
		;
connectAttr "MaterialScripFleckIrregularPatchY.o1" "MaterialScripFleckIrregularPatchVV.i1"
		;
connectAttr "MaterialScripFleckIrregularPatchY.o1" "MaterialScripFleckIrregularPatchVV.i2"
		;
connectAttr "MaterialScripFleckIrregularPatchRadius0.o" "MaterialScripFleckIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialScripFleckIrregularPatchRadius1.o" "MaterialScripFleckIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialScripFleckIrregularPatchUU.o" "MaterialScripFleckIrregularPatchRadius0.i1"
		;
connectAttr "MaterialScripFleckIrregularPatchVV.o" "MaterialScripFleckIrregularPatchRadius1.i1"
		;
connectAttr "MaterialScripFleckFeather0.o" "MaterialScripFleckFeather.i1[0]";
connectAttr "MaterialScripFleckFeather1.o" "MaterialScripFleckFeather.i1[1]";
connectAttr "MaterialScripFleckFeather2.o" "MaterialScripFleckFeather.i1[2]";
connectAttr "MaterialScripFleckFeather3.o" "MaterialScripFleckFeather.i1[3]";
connectAttr "MaterialScripFleckIrregularPatchRadius.o1" "MaterialScripFleckFeather0.i1"
		;
connectAttr "MaterialScripFleckVelour.ocr" "MaterialScripFleckFeather1.i1";
connectAttr "MaterialScripFleckColourCloud.ocr" "MaterialScripFleckFeather2.i1";
connectAttr "MaterialScripFleckFinalTooth.ocr" "MaterialScripFleckFeather3.i1";
connectAttr "MaterialScripFleckFuzzMatrix.o" "MaterialScripFleckFuzz.uv";
connectAttr "MaterialScripFleckFuzzMatrix.ofs" "MaterialScripFleckFuzz.fs";
connectAttr "MaterialScripFleckColonyMatrix.o" "MaterialScripFleckColony.uv";
connectAttr "MaterialScripFleckColonyMatrix.ofs" "MaterialScripFleckColony.fs";
connectAttr "MaterialScripFleckSupportToothMatrix.o" "MaterialScripFleckSupportTooth.uv"
		;
connectAttr "MaterialScripFleckSupportToothMatrix.ofs" "MaterialScripFleckSupportTooth.fs"
		;
connectAttr "MaterialScripFleckCaught0.o" "MaterialScripFleckCaught.i1[0]";
connectAttr "MaterialScripFleckCaught1.o" "MaterialScripFleckCaught.i1[1]";
connectAttr "MaterialScripFleckCaught2.o" "MaterialScripFleckCaught.i1[2]";
connectAttr "MaterialScripFleckColourCloud.ocr" "MaterialScripFleckCaught0.i1";
connectAttr "MaterialScripFleckSupportTooth.ocr" "MaterialScripFleckCaught1.i1";
connectAttr "MaterialScripFleckFinalTooth.ocr" "MaterialScripFleckCaught2.i1";
connectAttr "MaterialScripFleckIsland0.o" "MaterialScripFleckIsland.i1[0]";
connectAttr "MaterialScripFleckIsland1.o" "MaterialScripFleckIsland.i1[1]";
connectAttr "MaterialScripFleckIsland2.o" "MaterialScripFleckIsland.i1[2]";
connectAttr "MaterialScripFleckColony.ocr" "MaterialScripFleckIsland0.i1";
connectAttr "MaterialScripFleckVelour.ocr" "MaterialScripFleckIsland1.i1";
connectAttr "MaterialScripFleckCaught.o1" "MaterialScripFleckIsland2.i1";
connectAttr "MaterialScripFleckRust0.o" "MaterialScripFleckRust.i1[0]";
connectAttr "MaterialScripFleckRust1.o" "MaterialScripFleckRust.i1[1]";
connectAttr "MaterialScripFleckRust2.o" "MaterialScripFleckRust.i1[2]";
connectAttr "MaterialScripFleckColony.ocr" "MaterialScripFleckRust0.i1";
connectAttr "MaterialScripFleckVelour.ocr" "MaterialScripFleckRust1.i1";
connectAttr "MaterialScripFleckCaught.o1" "MaterialScripFleckRust2.i1";
connectAttr "MaterialScripFleckPaper0.o" "MaterialScripFleckPaper.i1[0]";
connectAttr "MaterialScripFleckPaper1.o" "MaterialScripFleckPaper.i1[1]";
connectAttr "MaterialScripFleckSupportTooth.ocr" "MaterialScripFleckPaper0.i1";
connectAttr "MaterialScripFleckFuzz.ocr" "MaterialScripFleckPaper1.i1";
connectAttr "MaterialScripFleckSize0.o" "MaterialScripFleckSize.i1[0]";
connectAttr "MaterialScripFleckSize1.o" "MaterialScripFleckSize.i1[1]";
connectAttr "MaterialScripFleckSupportTooth.ocr" "MaterialScripFleckSize0.i1";
connectAttr "MaterialScripFleckVelour.ocr" "MaterialScripFleckSize1.i1";
connectAttr "MaterialScripFleckHalos0.o" "MaterialScripFleckHalos.i1[0]";
connectAttr "MaterialScripFleckHalos1.o" "MaterialScripFleckHalos.i1[1]";
connectAttr "MaterialScripFleckHalos2.o" "MaterialScripFleckHalos.i1[2]";
connectAttr "MaterialScripFleckColony.ocr" "MaterialScripFleckHalos0.i1";
connectAttr "MaterialScripFleckVelour.ocr" "MaterialScripFleckHalos1.i1";
connectAttr "MaterialScripFleckColourCloud.ocr" "MaterialScripFleckHalos2.i1";
connectAttr "MaterialScripFleckFeather.o1" "MaterialScripFleckAdhering.i1";
connectAttr "MaterialScripFleckRust.o1" "MaterialScripFleckAdhering.i2";
connectAttr "MaterialScripFleckAdhering.o" "MaterialScripFleckOccupiedLimit.ipr"
		;
connectAttr "MaterialScripFleckOccupiedLimit.opr" "MaterialScripFleckOccupied.v"
		;
connectAttr "MaterialScripFleckHalos.o1" "MaterialScripFleckColourInputLimit.ipr"
		;
connectAttr "MaterialScripFleckPaper.o1" "MaterialScripFleckReliefInputLimit.ipr"
		;
connectAttr "MaterialScripFleckSize.o1" "MaterialScripFleckFinishInputLimit.ipr"
		;
connectAttr "MaterialScripFleckColourInputLimit.opr" "MaterialScripFleckBody.v";
connectAttr "MaterialScripFleckFinishInputLimit.opr" "MaterialScripFleckFinish.v"
		;
connectAttr "MaterialScripFleckReliefInputLimit.opr" "MaterialScripFleckFieldSection.v"
		;
connectAttr "MaterialScripFleckBody.oc" "MaterialScripFleck.base_color";
connectAttr "MaterialScripFleckFinish.ocr" "MaterialScripFleck.specular_roughness"
		;
connectAttr "MaterialScripFleckImpression.o" "MaterialScripFleck.n";
connectAttr "MaterialScripFleckBody.oc" "MaterialScripFleck.subsurface_color";
connectAttr "MaterialScripFleckOccupied.oc" "MaterialScripFleck.opacity";
connectAttr "MaterialScripFleckFieldSection.ocr" "MaterialScripFleckImpression.bv"
		;
connectAttr "MaterialScripFleck.out" "MaterialScripFleckCasting.ss";
connectAttr "MaterialScripFleckCouponShape.iog" "MaterialScripFleckCasting.dsm" 
		-na;
connectAttr "MaterialScripFleckCasting.msg" "materialInfo14.sg";
connectAttr "polyCube14.out" "polyBevel14.ip";
connectAttr "MaterialScripFleckCouponShape.wm" "polyBevel14.mp";
connectAttr "MaterialScripFleckFieldSection.ocr" "MaterialScripFleckRead.i1x";
connectAttr "MaterialScripFleckFinish.ocr" "MaterialScripFleckRead.i1y";
connectAttr "MaterialScripFleckOccupied.ocr" "MaterialScripFleckRead.i1z";
connectAttr "MaterialFlockPatchBreadthFrame.o" "MaterialFlockPatchBreadth.uv";
connectAttr "MaterialFlockPatchBreadthFrame.ofs" "MaterialFlockPatchBreadth.fs";
connectAttr "MaterialFlockPatchLengthFrame.o" "MaterialFlockPatchLength.uv";
connectAttr "MaterialFlockPatchLengthFrame.ofs" "MaterialFlockPatchLength.fs";
connectAttr "MaterialFlockPatchColourCloudMatrix.o" "MaterialFlockPatchColourCloud.uv"
		;
connectAttr "MaterialFlockPatchColourCloudMatrix.ofs" "MaterialFlockPatchColourCloud.fs"
		;
connectAttr "MaterialFlockPatchVelourMatrix.o" "MaterialFlockPatchVelour.uv";
connectAttr "MaterialFlockPatchVelourMatrix.ofs" "MaterialFlockPatchVelour.fs";
connectAttr "MaterialFlockPatchFinalToothMatrix.o" "MaterialFlockPatchFinalTooth.uv"
		;
connectAttr "MaterialFlockPatchFinalToothMatrix.ofs" "MaterialFlockPatchFinalTooth.fs"
		;
connectAttr "MaterialFlockPatchFold0.o" "MaterialFlockPatchFold.i1[0]";
connectAttr "MaterialFlockPatchFold1.o" "MaterialFlockPatchFold.i1[1]";
connectAttr "MaterialFlockPatchFold2.o" "MaterialFlockPatchFold.i1[2]";
connectAttr "MaterialFlockPatchBreadth.ocr" "MaterialFlockPatchFold0.i1";
connectAttr "MaterialFlockPatchColourCloud.ocr" "MaterialFlockPatchFold1.i1";
connectAttr "MaterialFlockPatchVelour.ocr" "MaterialFlockPatchFold2.i1";
connectAttr "MaterialFlockPatchIrregularPatchX0.o" "MaterialFlockPatchIrregularPatchX.i1[0]"
		;
connectAttr "MaterialFlockPatchIrregularPatchX1.o" "MaterialFlockPatchIrregularPatchX.i1[1]"
		;
connectAttr "MaterialFlockPatchFold.o1" "MaterialFlockPatchIrregularPatchX0.i1";
connectAttr "MaterialFlockPatchLength.ocr" "MaterialFlockPatchIrregularPatchX1.i1"
		;
connectAttr "MaterialFlockPatchIrregularPatchY0.o" "MaterialFlockPatchIrregularPatchY.i1[0]"
		;
connectAttr "MaterialFlockPatchIrregularPatchY1.o" "MaterialFlockPatchIrregularPatchY.i1[1]"
		;
connectAttr "MaterialFlockPatchFold.o1" "MaterialFlockPatchIrregularPatchY0.i1";
connectAttr "MaterialFlockPatchLength.ocr" "MaterialFlockPatchIrregularPatchY1.i1"
		;
connectAttr "MaterialFlockPatchIrregularPatchX.o1" "MaterialFlockPatchIrregularPatchUU.i1"
		;
connectAttr "MaterialFlockPatchIrregularPatchX.o1" "MaterialFlockPatchIrregularPatchUU.i2"
		;
connectAttr "MaterialFlockPatchIrregularPatchY.o1" "MaterialFlockPatchIrregularPatchVV.i1"
		;
connectAttr "MaterialFlockPatchIrregularPatchY.o1" "MaterialFlockPatchIrregularPatchVV.i2"
		;
connectAttr "MaterialFlockPatchIrregularPatchRadius0.o" "MaterialFlockPatchIrregularPatchRadius.i1[0]"
		;
connectAttr "MaterialFlockPatchIrregularPatchRadius1.o" "MaterialFlockPatchIrregularPatchRadius.i1[1]"
		;
connectAttr "MaterialFlockPatchIrregularPatchUU.o" "MaterialFlockPatchIrregularPatchRadius0.i1"
		;
connectAttr "MaterialFlockPatchIrregularPatchVV.o" "MaterialFlockPatchIrregularPatchRadius1.i1"
		;
connectAttr "MaterialFlockPatchFeather0.o" "MaterialFlockPatchFeather.i1[0]";
connectAttr "MaterialFlockPatchFeather1.o" "MaterialFlockPatchFeather.i1[1]";
connectAttr "MaterialFlockPatchFeather2.o" "MaterialFlockPatchFeather.i1[2]";
connectAttr "MaterialFlockPatchFeather3.o" "MaterialFlockPatchFeather.i1[3]";
connectAttr "MaterialFlockPatchIrregularPatchRadius.o1" "MaterialFlockPatchFeather0.i1"
		;
connectAttr "MaterialFlockPatchVelour.ocr" "MaterialFlockPatchFeather1.i1";
connectAttr "MaterialFlockPatchColourCloud.ocr" "MaterialFlockPatchFeather2.i1";
connectAttr "MaterialFlockPatchFinalTooth.ocr" "MaterialFlockPatchFeather3.i1";
connectAttr "MaterialFlockPatchFuzzMatrix.o" "MaterialFlockPatchFuzz.uv";
connectAttr "MaterialFlockPatchFuzzMatrix.ofs" "MaterialFlockPatchFuzz.fs";
connectAttr "MaterialFlockPatchColonyMatrix.o" "MaterialFlockPatchColony.uv";
connectAttr "MaterialFlockPatchColonyMatrix.ofs" "MaterialFlockPatchColony.fs";
connectAttr "MaterialFlockPatchSupportToothMatrix.o" "MaterialFlockPatchSupportTooth.uv"
		;
connectAttr "MaterialFlockPatchSupportToothMatrix.ofs" "MaterialFlockPatchSupportTooth.fs"
		;
connectAttr "MaterialFlockPatchCaught0.o" "MaterialFlockPatchCaught.i1[0]";
connectAttr "MaterialFlockPatchCaught1.o" "MaterialFlockPatchCaught.i1[1]";
connectAttr "MaterialFlockPatchCaught2.o" "MaterialFlockPatchCaught.i1[2]";
connectAttr "MaterialFlockPatchColourCloud.ocr" "MaterialFlockPatchCaught0.i1";
connectAttr "MaterialFlockPatchSupportTooth.ocr" "MaterialFlockPatchCaught1.i1";
connectAttr "MaterialFlockPatchFinalTooth.ocr" "MaterialFlockPatchCaught2.i1";
connectAttr "MaterialFlockPatchIsland0.o" "MaterialFlockPatchIsland.i1[0]";
connectAttr "MaterialFlockPatchIsland1.o" "MaterialFlockPatchIsland.i1[1]";
connectAttr "MaterialFlockPatchIsland2.o" "MaterialFlockPatchIsland.i1[2]";
connectAttr "MaterialFlockPatchColony.ocr" "MaterialFlockPatchIsland0.i1";
connectAttr "MaterialFlockPatchVelour.ocr" "MaterialFlockPatchIsland1.i1";
connectAttr "MaterialFlockPatchCaught.o1" "MaterialFlockPatchIsland2.i1";
connectAttr "MaterialFlockPatchFilamentMatrix.o" "MaterialFlockPatchFilament.uv"
		;
connectAttr "MaterialFlockPatchFilamentMatrix.ofs" "MaterialFlockPatchFilament.fs"
		;
connectAttr "MaterialFlockPatchTuft0.o" "MaterialFlockPatchTuft.i1[0]";
connectAttr "MaterialFlockPatchTuft1.o" "MaterialFlockPatchTuft.i1[1]";
connectAttr "MaterialFlockPatchTuft2.o" "MaterialFlockPatchTuft.i1[2]";
connectAttr "MaterialFlockPatchIsland.o1" "MaterialFlockPatchTuft0.i1";
connectAttr "MaterialFlockPatchFuzz.ocr" "MaterialFlockPatchTuft1.i1";
connectAttr "MaterialFlockPatchFilament.ocr" "MaterialFlockPatchTuft2.i1";
connectAttr "MaterialFlockPatchBunches0.o" "MaterialFlockPatchBunches.i1[0]";
connectAttr "MaterialFlockPatchBunches1.o" "MaterialFlockPatchBunches.i1[1]";
connectAttr "MaterialFlockPatchBunches2.o" "MaterialFlockPatchBunches.i1[2]";
connectAttr "MaterialFlockPatchIsland.o1" "MaterialFlockPatchBunches0.i1";
connectAttr "MaterialFlockPatchFilament.ocr" "MaterialFlockPatchBunches1.i1";
connectAttr "MaterialFlockPatchFinalTooth.ocr" "MaterialFlockPatchBunches2.i1";
connectAttr "MaterialFlockPatchSpots0.o" "MaterialFlockPatchSpots.i1[0]";
connectAttr "MaterialFlockPatchSpots1.o" "MaterialFlockPatchSpots.i1[1]";
connectAttr "MaterialFlockPatchSpots2.o" "MaterialFlockPatchSpots.i1[2]";
connectAttr "MaterialFlockPatchFinalTooth.ocr" "MaterialFlockPatchSpots0.i1";
connectAttr "MaterialFlockPatchSupportTooth.ocr" "MaterialFlockPatchSpots1.i1";
connectAttr "MaterialFlockPatchFilament.ocr" "MaterialFlockPatchSpots2.i1";
connectAttr "MaterialFlockPatchVariegation0.o" "MaterialFlockPatchVariegation.i1[0]"
		;
connectAttr "MaterialFlockPatchVariegation1.o" "MaterialFlockPatchVariegation.i1[1]"
		;
connectAttr "MaterialFlockPatchVariegation2.o" "MaterialFlockPatchVariegation.i1[2]"
		;
connectAttr "MaterialFlockPatchVariegation3.o" "MaterialFlockPatchVariegation.i1[3]"
		;
connectAttr "MaterialFlockPatchColony.ocr" "MaterialFlockPatchVariegation0.i1";
connectAttr "MaterialFlockPatchColourCloud.ocr" "MaterialFlockPatchVariegation1.i1"
		;
connectAttr "MaterialFlockPatchFilament.ocr" "MaterialFlockPatchVariegation2.i1"
		;
connectAttr "MaterialFlockPatchSupportTooth.ocr" "MaterialFlockPatchVariegation3.i1"
		;
connectAttr "MaterialFlockPatchFeather.o1" "MaterialFlockPatchAdhering.i1";
connectAttr "MaterialFlockPatchTuft.o1" "MaterialFlockPatchAdhering.i2";
connectAttr "MaterialFlockPatchAdhering.o" "MaterialFlockPatchOccupiedLimit.ipr"
		;
connectAttr "MaterialFlockPatchOccupiedLimit.opr" "MaterialFlockPatchOccupied.v"
		;
connectAttr "MaterialFlockPatchVariegation.o1" "MaterialFlockPatchColourInputLimit.ipr"
		;
connectAttr "MaterialFlockPatchBunches.o1" "MaterialFlockPatchReliefInputLimit.ipr"
		;
connectAttr "MaterialFlockPatchSpots.o1" "MaterialFlockPatchFinishInputLimit.ipr"
		;
connectAttr "MaterialFlockPatchColourInputLimit.opr" "MaterialFlockPatchBody.v";
connectAttr "MaterialFlockPatchFinishInputLimit.opr" "MaterialFlockPatchFinish.v"
		;
connectAttr "MaterialFlockPatchReliefInputLimit.opr" "MaterialFlockPatchFieldSection.v"
		;
connectAttr "MaterialFlockPatchBody.oc" "MaterialFlockPatch.base_color";
connectAttr "MaterialFlockPatchFinish.ocr" "MaterialFlockPatch.specular_roughness"
		;
connectAttr "MaterialFlockPatchImpression.o" "MaterialFlockPatch.n";
connectAttr "MaterialFlockPatchBody.oc" "MaterialFlockPatch.subsurface_color";
connectAttr "MaterialFlockPatchOccupied.oc" "MaterialFlockPatch.opacity";
connectAttr "MaterialFlockPatchFieldSection.ocr" "MaterialFlockPatchImpression.bv"
		;
connectAttr "MaterialFlockPatch.out" "MaterialFlockPatchCasting.ss";
connectAttr "MaterialFlockPatchCouponShape.iog" "MaterialFlockPatchCasting.dsm" 
		-na;
connectAttr "MaterialFlockPatchCasting.msg" "materialInfo15.sg";
connectAttr "polyCube15.out" "polyBevel15.ip";
connectAttr "MaterialFlockPatchCouponShape.wm" "polyBevel15.mp";
connectAttr "MaterialFlockPatchFieldSection.ocr" "MaterialFlockPatchRead.i1x";
connectAttr "MaterialFlockPatchFinish.ocr" "MaterialFlockPatchRead.i1y";
connectAttr "MaterialFlockPatchOccupied.ocr" "MaterialFlockPatchRead.i1z";
connectAttr "MaterialSleeperThreadsCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialJointCordsCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialArchFanCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBehindSkirtingCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialRustPlateCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialLedgerMouldCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialStairBloomCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialHollandFleckCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSackTuftCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialHarnessBloomCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialHarnessSpewCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBuffDotsCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialEndpaperStainCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialScripFleckCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialFlockPatchCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSleeperThreads.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialJointCords.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialArchFan.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBehindSkirting.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialRustPlate.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialLedgerMould.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialStairBloom.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialHollandFleck.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSackTuft.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialHarnessBloom.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialHarnessSpew.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBuffDots.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialEndpaperStain.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialScripFleck.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialFlockPatch.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSleeperThreadsBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSleeperThreadsFold0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsFold1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsFold2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFeather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsFeather0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFeather1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFeather2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFeather3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFuzzMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsStem.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSleeperThreadsStem0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsLongFork.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsWanderMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsCordAxis.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsCordAxis0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsCordAxis1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsCordAxis2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsThickCordsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsSideForks.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsSideForks0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsSideForks1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsSideForks2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFineCordsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsThreadlets.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFibrous.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsFibrous0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFibrous1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFibrous2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFibrous3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFibrous4.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsLimited.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsPaleThreads.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsPaleThreads0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsPaleThreads1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsPaleThreads2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsPaleThreads3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsLifting.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSleeperThreadsLifting0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsLifting1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsLifting2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsLifting3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSleeperThreadsFibreWidth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFibreWidth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFibreWidth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSleeperThreadsRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsVelourMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsStem.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsStem0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsLongFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsWanderMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsCordAxis.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsCordAxis0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsCordAxis1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsCordAxis2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsThickCordsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsSideForks.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsSideForks0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsSideForks1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsSideForks2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsFineCordsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsThreadlets.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsFibrous.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFibrous0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFibrous1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFibrous2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFibrous3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFibrous4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsLimited.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsPaleThreads.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsPaleThreads0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsPaleThreads1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsPaleThreads2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsPaleThreads3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialJointCordsLifting.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsLifting0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsLifting1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsLifting2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsLifting3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialJointCordsFibreWidth.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsFibreWidth0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsFibreWidth1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialJointCordsImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialJointCordsRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanLengthFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanIrregularPatchX.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialArchFanIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchY.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialArchFanIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanStem.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanStem0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanLongFork.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanWanderMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanCordAxis.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanCordAxis0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanCordAxis1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanCordAxis2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanThickCordsLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialArchFanSideForks.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanSideForks0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanSideForks1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanSideForks2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFineCordsLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanThreadlets.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanDowny.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanDowny0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanDowny1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanDowny2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanDowny3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanDowny4.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanLimited.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanOccupiedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanPaleThreads.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanPaleThreads0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanPaleThreads1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanPaleThreads2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanPaleThreads3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialArchFanLifting.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanLifting0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanLifting1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanLifting2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanLifting3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFibreWidth.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFibreWidth0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanFibreWidth1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialArchFanImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialArchFanRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBehindSkirtingBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBehindSkirtingFold0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingFold1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingFold2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFeather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingFeather0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingFeather1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingFeather2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingFeather3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingFuzzMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingStem.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBehindSkirtingStem0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingLongFork.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingWanderMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingCordAxis.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingCordAxis0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingCordAxis1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingCordAxis2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingThickCordsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingSideForks.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingSideForks0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingSideForks1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingSideForks2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFineCordsLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingThreadlets.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingDowny.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingDowny0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingDowny1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingDowny2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingDowny3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingDowny4.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingLimited.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingPaleThreads.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingPaleThreads0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingPaleThreads1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingPaleThreads2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingPaleThreads3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingLifting.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBehindSkirtingLifting0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingLifting1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingLifting2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingLifting3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBehindSkirtingFibreWidth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFibreWidth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFibreWidth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBehindSkirtingRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateFleshEdge.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateFleshEdge0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateFleshEdge1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateFleshEdge2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateFoldedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateChannelsLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialRustPlateFruitCrustHalf.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateFruitCrustHalf0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateFruitCrustLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateOccupiedLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialRustPlatePaleSpillLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateRustPlate.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialRustPlateRustPlate0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateRustPlate1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateRustPlate2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateRustPlate3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateThickPlate.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateThickPlate0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateThickPlate1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateThickPlate2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateOrangeDust.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateOrangeDust0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateOrangeDust1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialRustPlateImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialRustPlateRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerMouldColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldFeather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldFeather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldFeather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldFeather3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldColonyMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldFilamentMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldBunches.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldBunches0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldBunches1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldBunches2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerMouldVariegation.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerMouldVariegation0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldVariegation1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldVariegation2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldVariegation3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldAdhering.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerMouldImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerMouldRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialStairBloomColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomVelourMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialStairBloomColonyMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomFilamentMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomBunches.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomBunches0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomBunches1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomBunches2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomVariegation.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialStairBloomVariegation0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomVariegation1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomVariegation2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomVariegation3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialStairBloomAdhering.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialStairBloomOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialStairBloomImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialStairBloomRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckFeather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckFeather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckFeather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckFeather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckFeather3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckFuzzMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialHollandFleckColonyMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckCaught0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckCaught1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckCaught2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckIsland0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckIsland1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckIsland2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckFilamentMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckBunches.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckBunches0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckBunches1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckBunches2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHollandFleckVariegation.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckVariegation0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckVariegation1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckVariegation2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckVariegation3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckAdhering.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHollandFleckOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHollandFleckImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialHollandFleckRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftColonyMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftFilamentMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSackTuftTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftBunches.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftBunches0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftBunches1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftBunches2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftVariegation.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftVariegation0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftVariegation1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftVariegation2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftVariegation3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftAdhering.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftOccupiedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSackTuftColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSackTuftImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSackTuftRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomFeather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomFeather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomFeather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomFeather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomFeather3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomFuzzMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialHarnessBloomColonyMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomCaught0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomCaught1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomCaught2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomIsland0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomIsland1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomIsland2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomFilamentMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomBunches.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomBunches0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomBunches1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomBunches2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessBloomVariegation.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomVariegation0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomVariegation1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomVariegation2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomVariegation3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomAdhering.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessBloomOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessBloomImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialHarnessBloomRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialHarnessSpewColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewFeather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewFeather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewFeather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewFeather3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewColonyMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewScalesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewCrystal.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewCrystal0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewCrystal1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewCrystal2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewLipids.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewLipids0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewLipids1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewDryCoat.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewDryCoat0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewDryCoat1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewHaze.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewHaze0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewHaze1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewHaze2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialHarnessSpewAdhering.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialHarnessSpewImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialHarnessSpewRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsColonyMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsFilamentMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBuffDotsTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsBunches.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsBunches0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsBunches1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsBunches2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsVariegation.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsVariegation0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsVariegation1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsVariegation2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsVariegation3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsAdhering.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsOccupiedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBuffDotsColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBuffDotsImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBuffDotsRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainFeather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainFeather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainFeather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainFeather2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainFeather3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainFuzzMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainColonyMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainCaught.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainCaught0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainCaught1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainCaught2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainIsland.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainIsland0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainIsland1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainIsland2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainRust.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainRust0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainRust1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainRust2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainPaper.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainPaper0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainPaper1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainSize.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainSize0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainSize1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainHalos.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialEndpaperStainHalos0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainHalos1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainHalos2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainAdhering.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialEndpaperStainOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialEndpaperStainRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialScripFleckLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialScripFleckColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckVelourMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialScripFleckFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialScripFleckColonyMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialScripFleckSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckRust.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckRust0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckRust1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckRust2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckPaper.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckPaper0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckPaper1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckSize.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckSize0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckSize1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckHalos.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckHalos0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckHalos1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckHalos2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckAdhering.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialScripFleckOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialScripFleckImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialScripFleckRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchBreadthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialFlockPatchColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchVelourMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchFold.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFold0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFold1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFold2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchIrregularPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchIrregularPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchFeather.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFeather0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFeather1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFeather2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFeather3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFuzzMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialFlockPatchColonyMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchSupportToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchCaught.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchCaught0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchCaught1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchCaught2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchIsland.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchIsland0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchIsland1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchIsland2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchFilamentMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchTuft.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchTuft0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchTuft1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchTuft2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchBunches.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchBunches0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchBunches1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchBunches2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchSpots.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchSpots0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchSpots1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchSpots2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchVariegation.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialFlockPatchVariegation0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchVariegation1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchVariegation2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchVariegation3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialFlockPatchAdhering.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialFlockPatchOccupiedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialFlockPatchImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialFlockPatchRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "MaterialSleeperThreadsBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsColourCloud.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSleeperThreadsVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsFinalTooth.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSleeperThreadsFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsWander.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsThickCords.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSleeperThreadsFineCords.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSleeperThreadsFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialJointCordsBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsWander.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsThickCords.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsFineCords.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialJointCordsFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanWander.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanThickCords.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanFineCords.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialArchFanFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingColourCloud.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBehindSkirtingVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingFinalTooth.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBehindSkirtingFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingWander.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingThickCords.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBehindSkirtingFineCords.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBehindSkirtingFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialRustPlateBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateFolded.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateChannels.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateFruitCrust.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlatePaleSpill.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialRustPlateFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerMouldFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialStairBloomFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckSupportTooth.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialHollandFleckFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHollandFleckFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSackTuftBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSackTuftFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomSupportTooth.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialHarnessBloomFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessBloomFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialHarnessSpewBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewScales.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialHarnessSpewFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBuffDotsFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainColourCloud.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialEndpaperStainVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainSupportTooth.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialEndpaperStainOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialEndpaperStainFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialScripFleckBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialScripFleckFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchFuzz.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchColony.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchSupportTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchFilament.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchOccupied.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialFlockPatchFieldSection.msg" ":defaultTextureList1.tx" -na;
// End of Damp.ma
