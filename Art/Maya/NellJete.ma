//Maya ASCII 2027ff03 scene
//Name: NellJete.ma
//Last modified: Tue, Dec 15, 2026 10:32:45 AM
//Codeset: UTF-8
requires maya "2027ff03";
currentUnit -l centimeter -a degree -t ntscf;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "3A796DCF-1B49-20BA-CAF7-CE8D73F97A67";
createNode transform -s -n "persp";
	rename -uid "C184143A-E442-872E-37A8-768084A26A87";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "C4434DA6-2342-D1B8-501E-E1A6C801AAE0";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "84EF3B3D-B54A-3090-1830-CFAED06E24D6";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "B94FC613-D949-7005-03B2-869BD3048B24";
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
	rename -uid "19BD9576-0544-DE3F-B074-119633DD4958";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "269E8D54-7041-133A-147D-5BBF79DD4881";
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
	rename -uid "C1F5B04A-D541-68D1-D34C-D3AE21C9E919";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "377F1B8B-5847-61EF-E7B6-35A8135606F7";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "Nell_Jete";
	rename -uid "6FF4A047-7046-8BF2-8404-ABBC1C22FBF6";
	addAttr -ci true -k true -sn "leadFrontCm" -ln "leadFrontCm" -at "double";
	addAttr -ci true -k true -sn "leadSideCm" -ln "leadSideCm" -at "double";
	addAttr -ci true -k true -sn "foldFrontCm" -ln "foldFrontCm" -at "double";
	addAttr -ci true -k true -sn "foldSideCm" -ln "foldSideCm" -at "double";
	addAttr -ci true -k true -sn "foldUpCm" -ln "foldUpCm" -at "double";
	addAttr -ci true -k true -sn "leadPointDeg" -ln "leadPointDeg" -at "double";
	addAttr -ci true -k true -sn "foldPointDeg" -ln "foldPointDeg" -at "double";
	addAttr -ci true -k true -sn "foldOpenDeg" -ln "foldOpenDeg" -at "double";
	addAttr -ci true -k true -sn "inclineDeg" -ln "inclineDeg" -at "double";
	addAttr -ci true -k true -sn "bankDeg" -ln "bankDeg" -at "double";
	addAttr -ci true -k true -sn "spotDeg" -ln "spotDeg" -at "double";
	addAttr -ci true -k true -sn "turnDeg" -ln "turnDeg" -at "double";
	addAttr -ci true -k true -sn "leadArmCm" -ln "leadArmCm" -at "double";
	addAttr -ci true -k true -sn "leadHandCm" -ln "leadHandCm" -at "double";
	addAttr -ci true -k true -sn "leadAheadCm" -ln "leadAheadCm" -at "double";
	addAttr -ci true -k true -sn "highArmCm" -ln "highArmCm" -at "double";
	addAttr -ci true -k true -sn "highHandCm" -ln "highHandCm" -at "double";
	addAttr -ci true -k true -sn "highAheadCm" -ln "highAheadCm" -at "double";
	setAttr -l on -k off ".v";
	setAttr -l on -k off ".tx";
	setAttr -l on -k off ".ty";
	setAttr -l on -k off ".tz";
	setAttr -l on -k off ".rx";
	setAttr -l on -k off ".ry";
	setAttr -l on -k off ".rz";
	setAttr -l on -k off ".sx";
	setAttr -l on -k off ".sy";
	setAttr -l on -k off ".sz";
	setAttr -k on ".leadFrontCm";
	setAttr -k on ".leadSideCm";
	setAttr -k on ".foldFrontCm";
	setAttr -k on ".foldSideCm";
	setAttr -k on ".foldUpCm";
	setAttr -k on ".leadPointDeg";
	setAttr -k on ".foldPointDeg";
	setAttr -k on ".foldOpenDeg";
	setAttr -k on ".inclineDeg";
	setAttr -k on ".bankDeg";
	setAttr -k on ".spotDeg";
	setAttr -k on ".turnDeg";
	setAttr -k on ".leadArmCm";
	setAttr -k on ".leadHandCm";
	setAttr -k on ".leadAheadCm";
	setAttr -k on ".highArmCm";
	setAttr -k on ".highHandCm";
	setAttr -k on ".highAheadCm";
createNode lightLinker -s -n "lightLinker1";
	rename -uid "7B117A5D-A449-1141-76C4-BEB8E6FB8143";
	setAttr -s 2 ".lnk";
	setAttr -s 2 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "D76958FC-1942-28F1-3876-6C9AA2DE4F01";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "FE655E38-AE4F-8B54-0E5E-4DADE05B8C40";
createNode displayLayerManager -n "layerManager";
	rename -uid "E5D87AAD-FE46-898A-CA74-D3BD4A1C5030";
createNode displayLayer -n "defaultLayer";
	rename -uid "F70FDABB-7347-EA19-A13A-E99561F3CE85";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "27FECA21-7D4A-1319-E20C-62A24E7574B9";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "642A8592-1D44-C688-7060-2AB39EBAC7AE";
	setAttr ".g" yes;
createNode animCurveTU -n "Nell_Jete_leadFrontCm";
	rename -uid "E70E53DC-624A-0A2E-BF72-B68DB727742D";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 11 2 19 8 26 14.8 32 15.7 38 7.8 44 0
		 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_leadSideCm";
	rename -uid "BC6ECC6A-BD4D-EAAF-E3C1-28880F0A5ED4";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 12 15 18 30.5 22.5 43 26 32 29 19.5
		 32.5 16.8 35 19.6 41 38 52 0 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTU -n "Nell_Jete_foldFrontCm";
	rename -uid "DD1ABAB6-6749-D572-2CBC-B89663A9C265";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 14 -2 19 -11 25 -22.2 31 -24.6 36 -21.1
		 43 -4.7 50 0 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_foldSideCm";
	rename -uid "1DA3CF0F-3F46-CC8D-930D-8DB3C0AF3623";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 0 15 -31 19 -32 22 -17.2 26 12.2 29.5 32.3
		 32 34.4 34.5 32.4 38 8.5 42 -3.6 48 0 61 0;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTU -n "Nell_Jete_foldUpCm";
	rename -uid "5671BAD6-B543-ACA3-8823-A9B8B0EE14F3";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 17 0 22 4.1 27 14.9 31 21 35 18.8 41 5.6
		 46 0 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_leadPointDeg";
	rename -uid "C48508AD-9142-077E-74F8-F2A6793AE217";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 12 0 19 17 28 27 34 30 38 13 41 0 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_foldPointDeg";
	rename -uid "AA702DF0-7A44-70FA-CC46-1F896D140F0A";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 17 0 22 22 29 33 35 35 41 14 45 0 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_foldOpenDeg";
	rename -uid "2A86B60B-314D-B841-8200-87BA7D4D7DF9";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 13 0 23 9 30 24 34 22 41 7 46 0 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_inclineDeg";
	rename -uid "952478DD-054B-6E66-1D49-7586A53AE25B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 8.6 15 5.1 24 -1.1 31 -1.7 39 2 45 10.2
		 53 3 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_bankDeg";
	rename -uid "FB0E7AF9-CE43-7F13-D6AD-57A1EFDFF72D";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 10 6.8 17 3.9 26 5.5 31 5.9 38 5.2 44 1.3
		 49 -4.6 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_spotDeg";
	rename -uid "0C695161-A84D-AD5D-E7CC-AEA246AF7CCD";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 7 7 14 17 22 27 31 25 42 17 52 3 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_turnDeg";
	rename -uid "5E4FBCF1-5646-5E63-095E-A387BC5B2949";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 9 -6 18 4 26 7.5 34 8 45 -6.4 52 -2.7
		 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_leadArmCm";
	rename -uid "D9999999-DD4C-817F-9153-0E8D1972B4FA";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 4.6 15 21 23 33.8 29 34.4 37 32.6
		 43 24 49 4.1 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_leadHandCm";
	rename -uid "7DF1CCE2-D74E-67C5-EEB2-798E034E3A62";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 8 -3 15 11.6 22 35.6 29 40.4 35 38.7
		 41 32 48 4.2 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_leadAheadCm";
	rename -uid "90323028-C045-772B-ACCF-BF93301EE2C7";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 9 10 18 7 28 1.6 34 0.4 45 7.7 51 4
		 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_highArmCm";
	rename -uid "543772DB-1D43-05BD-5E08-AF8A0C2FE4DF";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 9 3 15 17 20 25.6 28 14 32 10.4 38 15.5
		 44 24.5 51 5 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Jete_highHandCm";
	rename -uid "CED5CD02-FD4C-0BC5-E24C-30B26FC6A4C9";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 8 -4.3 14 7.9 20 38.6 26 64.5 32 76.4
		 37 73 42 62 49 20.3 56 2.3 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTU -n "Nell_Jete_highAheadCm";
	rename -uid "C3423287-4C41-DB60-B68D-B2A3DE581B26";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 -7 16 -11.3 25 -7.6 32 -2.5 41 -9
		 47 -8 55 0 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "43FD3110-C64D-2665-0974-CFA25FD76D68";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "8A5FE120-8A4A-39D2-E6E3-C9A16728B1C5";
	setAttr ".b" -type "string" "playbackOptions -min 1 -max 61 -ast 1 -aet 61 ";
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
	setAttr -s 2 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 6 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderingList1;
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
connectAttr "Nell_Jete_leadFrontCm.o" "Nell_Jete.leadFrontCm";
connectAttr "Nell_Jete_leadSideCm.o" "Nell_Jete.leadSideCm";
connectAttr "Nell_Jete_foldFrontCm.o" "Nell_Jete.foldFrontCm";
connectAttr "Nell_Jete_foldSideCm.o" "Nell_Jete.foldSideCm";
connectAttr "Nell_Jete_foldUpCm.o" "Nell_Jete.foldUpCm";
connectAttr "Nell_Jete_leadPointDeg.o" "Nell_Jete.leadPointDeg";
connectAttr "Nell_Jete_foldPointDeg.o" "Nell_Jete.foldPointDeg";
connectAttr "Nell_Jete_foldOpenDeg.o" "Nell_Jete.foldOpenDeg";
connectAttr "Nell_Jete_inclineDeg.o" "Nell_Jete.inclineDeg";
connectAttr "Nell_Jete_bankDeg.o" "Nell_Jete.bankDeg";
connectAttr "Nell_Jete_spotDeg.o" "Nell_Jete.spotDeg";
connectAttr "Nell_Jete_turnDeg.o" "Nell_Jete.turnDeg";
connectAttr "Nell_Jete_leadArmCm.o" "Nell_Jete.leadArmCm";
connectAttr "Nell_Jete_leadHandCm.o" "Nell_Jete.leadHandCm";
connectAttr "Nell_Jete_leadAheadCm.o" "Nell_Jete.leadAheadCm";
connectAttr "Nell_Jete_highArmCm.o" "Nell_Jete.highArmCm";
connectAttr "Nell_Jete_highHandCm.o" "Nell_Jete.highHandCm";
connectAttr "Nell_Jete_highAheadCm.o" "Nell_Jete.highAheadCm";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
// End of NellJete.ma
