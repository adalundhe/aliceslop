//Maya ASCII 2027ff03 scene
//Name: NellReady.ma
//Last modified: Tue, Dec 15, 2026 07:35:49 PM
//Codeset: UTF-8
requires maya "2027ff03";
currentUnit -l centimeter -a degree -t ntscf;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "1652E95A-2344-E1C5-8044-95B5A1FDC0CC";
createNode transform -s -n "persp";
	rename -uid "E989768F-0A40-7B58-77C4-EA9D37A0A1C9";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "51FEA4EE-F644-68A6-29ED-93ABA7D2EAF8";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "F0E51579-9649-6FCA-30F0-D1821A13B0C4";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "23A4C874-9D47-B6F1-3F7D-E5BCC30DAEC6";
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
	rename -uid "FEEE2C79-604D-1432-7020-DB8B51EE71DF";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "428EA0A5-6148-D939-B602-4088EE8CE0BD";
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
	rename -uid "05F9F1A8-8E45-22FB-4B02-74A440E0FF04";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "0410074A-E348-0513-DD8A-CA8E5A83658E";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "Nell_Ready";
	rename -uid "60823FBF-714D-A479-F32C-258ED42F5E15";
	addAttr -ci true -k true -sn "leftTurnDeg" -ln "leftTurnDeg" -at "double";
	addAttr -ci true -k true -sn "rightTurnDeg" -ln "rightTurnDeg" -at "double";
	addAttr -ci true -k true -sn "coilDeg" -ln "coilDeg" -at "double";
	addAttr -ci true -k true -sn "collarSetCm" -ln "collarSetCm" -at "double";
	addAttr -ci true -k true -sn "gather" -ln "gather" -at "double";
	addAttr -ci true -k true -sn "quietGrip" -ln "quietGrip" -at "double";
	addAttr -ci true -k true -sn "firmGrip" -ln "firmGrip" -at "double";
	addAttr -ci true -k true -sn "rightReachCm" -ln "rightReachCm" -at "double";
	addAttr -ci true -k true -sn "rightWidthCm" -ln "rightWidthCm" -at "double";
	addAttr -ci true -k true -sn "rightHeightCm" -ln "rightHeightCm" -at "double";
	addAttr -ci true -k true -sn "rightLookDeg" -ln "rightLookDeg" -at "double";
	addAttr -ci true -k true -sn "rightLiftDeg" -ln "rightLiftDeg" -at "double";
	addAttr -ci true -k true -sn "leftReachCm" -ln "leftReachCm" -at "double";
	addAttr -ci true -k true -sn "leftWidthCm" -ln "leftWidthCm" -at "double";
	addAttr -ci true -k true -sn "leftHeightCm" -ln "leftHeightCm" -at "double";
	addAttr -ci true -k true -sn "tuckCm" -ln "tuckCm" -at "double";
	addAttr -ci true -k true -sn "arcCm" -ln "arcCm" -at "double";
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
	setAttr -k on ".leftTurnDeg";
	setAttr -k on ".rightTurnDeg";
	setAttr -k on ".coilDeg";
	setAttr -k on ".collarSetCm";
	setAttr -k on ".gather";
	setAttr -k on ".quietGrip";
	setAttr -k on ".firmGrip";
	setAttr -k on ".rightReachCm";
	setAttr -k on ".rightWidthCm";
	setAttr -k on ".rightHeightCm";
	setAttr -k on ".rightLookDeg";
	setAttr -k on ".rightLiftDeg";
	setAttr -k on ".leftReachCm";
	setAttr -k on ".leftWidthCm";
	setAttr -k on ".leftHeightCm";
	setAttr -k on ".tuckCm";
	setAttr -k on ".arcCm";
createNode lightLinker -s -n "lightLinker1";
	rename -uid "983182D1-C940-9592-186C-95A36008B086";
	setAttr -s 2 ".lnk";
	setAttr -s 2 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "DB65406F-B844-14CF-A7E9-22B38085F56E";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "B49C2ED2-964E-E0CC-73E6-25B8311D358F";
createNode displayLayerManager -n "layerManager";
	rename -uid "FB9C7709-4F49-EF4B-3A80-D59769BE2926";
createNode displayLayer -n "defaultLayer";
	rename -uid "8574A724-204F-E871-0126-248AAD2C2B18";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "FCEF1C45-9142-D6A5-53B4-31B5E9E3EF9F";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "89D381D2-BF4A-C780-C016-0899BC1C7445";
	setAttr ".g" yes;
createNode animCurveTU -n "Nell_Ready_leftTurnDeg";
	rename -uid "A347A48A-F94C-AD54-B7C3-2F89298ED8E3";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 6 3.41 16 13.7 24 11.52 31 9.14 38 9.82
		 46 6.45 55 -0.73 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_rightTurnDeg";
	rename -uid "DDAB963D-A141-632B-0554-CC9BE68EFC30";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 6 -4.12 15 -14.61 25 -11.37 31 -10.32
		 37 -10.68 47 -5.25 55 0.67 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_coilDeg";
	rename -uid "2D4A3266-FB47-8C10-25EB-F1AAC40C01F9";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 6 1.81 14 4.12 22 2.27 31 1.26 39 1.96
		 45 2.31 53 0.05 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_collarSetCm";
	rename -uid "3F962C29-994F-D9F8-293C-59AB63AE8C3A";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 10 -0.71 16 -1.18 26 -0.36 31 -0.42
		 38 -0.49 47 -1.1 56 -0.23 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_gather";
	rename -uid "78605A66-E94F-E39A-1E1B-B4996BC5390B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 6 0.06 12 0.23 19 0.74 27 0.978 31 1
		 38 0.95 45 0.79 53 0.32 59 0.017 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTU -n "Nell_Ready_quietGrip";
	rename -uid "6F3FB887-4D49-B407-50C6-3290B2CF8A5B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 5 0.11 12 0.41 18 0.54 28 0.43 31 0.42
		 40 0.41 49 0.27 56 0.05 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Ready_firmGrip";
	rename -uid "C5179975-CD40-8D8C-F758-50A18E46768B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 7 0.25 14 0.72 20 0.89 26 0.83 31 0.79
		 37 0.77 45 0.68 51 0.44 58 0.06 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTU -n "Nell_Ready_rightReachCm";
	rename -uid "530277AE-554A-F6B7-F150-B4A8348DB2AC";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 6.25 18 19.64 24 26.91 31 28.4 38 29.18
		 46 21.16 54 7.82 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_rightWidthCm";
	rename -uid "27134E5D-D04D-7ABF-0F5B-50A50BAACD35";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 10 9.61 17 19.08 24 23.31 31 24.65 40 23.35
		 47 19.02 54 6.32 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_rightHeightCm";
	rename -uid "96D0BEE6-F244-5865-8DE1-E685FC8E291A";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 8 -2.44 16 -8.01 24 -6.31 31 -4.5 37 -4.7
		 46 -7.12 55 -0.89 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_rightLookDeg";
	rename -uid "93EE5DE8-D041-A6F4-2940-489E229E57FE";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 10 4.27 18 10.87 26 5.46 31 3.87 37 4.28
		 48 11.78 56 4.19 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_rightLiftDeg";
	rename -uid "283BC603-1B4F-06A8-DF07-B9AB85CE778F";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 -4.57 17 -5.21 23 4.38 31 12.7 37 11.63
		 46 -3.95 54 -5.13 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_leftReachCm";
	rename -uid "7B9DE3A1-E64D-FD9D-2656-2F99406684E4";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 7 4.16 14 12.52 20 23.64 27 28.01 31 27.6
		 40 28.8 46 22.3 53 9.01 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Ready_leftWidthCm";
	rename -uid "6283A335-A242-373B-9500-56B4A11700F9";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 -8.02 18 -16.31 25 -18.41 31 -17.59
		 41 -19.79 49 -14.21 56 -3.1 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_leftHeightCm";
	rename -uid "702FC39D-4D4D-EFE5-9BB6-B28AD892702B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 10 1.44 18 6.41 25 10.79 31 9.1 39 8.81
		 47 2.88 54 -0.69 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Ready_tuckCm";
	rename -uid "FFE2FF55-324B-0D76-6400-77B9DD8A6226";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 7 1.51 13 3.37 20 2.02 26 0.6 31 0 40 1.16
		 48 2.67 55 0.49 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Ready_arcCm";
	rename -uid "488E03A5-A04A-E509-04FC-028439E55DCD";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 6 1.15 13 4.78 21 3.18 29 0.24 31 0
		 37 0.72 43 2.91 49 3.13 56 0.44 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "87108AB8-044D-FC85-593F-80A1E355E6F9";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "54945AE0-E54B-45B1-8CCC-4892379DA392";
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
connectAttr "Nell_Ready_leftTurnDeg.o" "Nell_Ready.leftTurnDeg";
connectAttr "Nell_Ready_rightTurnDeg.o" "Nell_Ready.rightTurnDeg";
connectAttr "Nell_Ready_coilDeg.o" "Nell_Ready.coilDeg";
connectAttr "Nell_Ready_collarSetCm.o" "Nell_Ready.collarSetCm";
connectAttr "Nell_Ready_gather.o" "Nell_Ready.gather";
connectAttr "Nell_Ready_quietGrip.o" "Nell_Ready.quietGrip";
connectAttr "Nell_Ready_firmGrip.o" "Nell_Ready.firmGrip";
connectAttr "Nell_Ready_rightReachCm.o" "Nell_Ready.rightReachCm";
connectAttr "Nell_Ready_rightWidthCm.o" "Nell_Ready.rightWidthCm";
connectAttr "Nell_Ready_rightHeightCm.o" "Nell_Ready.rightHeightCm";
connectAttr "Nell_Ready_rightLookDeg.o" "Nell_Ready.rightLookDeg";
connectAttr "Nell_Ready_rightLiftDeg.o" "Nell_Ready.rightLiftDeg";
connectAttr "Nell_Ready_leftReachCm.o" "Nell_Ready.leftReachCm";
connectAttr "Nell_Ready_leftWidthCm.o" "Nell_Ready.leftWidthCm";
connectAttr "Nell_Ready_leftHeightCm.o" "Nell_Ready.leftHeightCm";
connectAttr "Nell_Ready_tuckCm.o" "Nell_Ready.tuckCm";
connectAttr "Nell_Ready_arcCm.o" "Nell_Ready.arcCm";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
// End of NellReady.ma
