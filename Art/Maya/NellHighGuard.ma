//Maya ASCII 2027ff03 scene
//Name: NellHighGuard.ma
//Last modified: Tue, Dec 15, 2026 06:23:24 PM
//Codeset: UTF-8
requires maya "2027ff03";
currentUnit -l centimeter -a degree -t ntscf;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "6B8904BA-1D4C-1799-930F-D19E0D9EA48F";
createNode transform -s -n "persp";
	rename -uid "E93D0F31-4D45-7EFD-EC6B-71832AE90DC3";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "DF762F75-1646-09CA-960E-D893EC913A3F";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "D5B247C5-8640-1993-FB75-3E82877818B8";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "A83205D6-664B-6084-B7FB-FCA803AB87BB";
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
	rename -uid "A60E1957-8446-E328-5D9C-E68A8A0A6FD3";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "16FEC240-4646-E8D9-D365-E393CE2CB6DE";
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
	rename -uid "29797472-634C-23B6-2755-9EAFA5387494";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "5EB74EDD-6241-F7A2-B979-54888FBBD95D";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "Nell_HighGuard";
	rename -uid "87A482BD-4C49-7671-43E6-21B89B715B0E";
	addAttr -ci true -k true -sn "sinkCm" -ln "sinkCm" -at "double";
	addAttr -ci true -k true -sn "backCm" -ln "backCm" -at "double";
	addAttr -ci true -k true -sn "shiftCm" -ln "shiftCm" -at "double";
	addAttr -ci true -k true -sn "leanDeg" -ln "leanDeg" -at "double";
	addAttr -ci true -k true -sn "yawDeg" -ln "yawDeg" -at "double";
	addAttr -ci true -k true -sn "bankDeg" -ln "bankDeg" -at "double";
	addAttr -ci true -k true -sn "roundDeg" -ln "roundDeg" -at "double";
	addAttr -ci true -k true -sn "openCollarCm" -ln "openCollarCm" -at "double";
	addAttr -ci true -k true -sn "highCollarCm" -ln "highCollarCm" -at "double";
	addAttr -ci true -k true -sn "openingCm" -ln "openingCm" -at "double";
	addAttr -ci true -k true -sn "spreadCm" -ln "spreadCm" -at "double";
	addAttr -ci true -k true -sn "rightFrontCm" -ln "rightFrontCm" -at "double";
	addAttr -ci true -k true -sn "rightSideCm" -ln "rightSideCm" -at "double";
	addAttr -ci true -k true -sn "rightRiseCm" -ln "rightRiseCm" -at "double";
	addAttr -ci true -k true -sn "leftFrontCm" -ln "leftFrontCm" -at "double";
	addAttr -ci true -k true -sn "leftSideCm" -ln "leftSideCm" -at "double";
	addAttr -ci true -k true -sn "leftRiseCm" -ln "leftRiseCm" -at "double";
	addAttr -ci true -k true -sn "crossDeg" -ln "crossDeg" -at "double";
	addAttr -ci true -k true -sn "inclineDeg" -ln "inclineDeg" -at "double";
	addAttr -ci true -k true -sn "stepBackCm" -ln "stepBackCm" -at "double";
	addAttr -ci true -k true -sn "stepOpenCm" -ln "stepOpenCm" -at "double";
	addAttr -ci true -k true -sn "stepTurnDeg" -ln "stepTurnDeg" -at "double";
	addAttr -ci true -k true -sn "flightCm" -ln "flightCm" -at "double";
	addAttr -ci true -k true -sn "pitchDeg" -ln "pitchDeg" -at "double";
	addAttr -ci true -k true -sn "unweight" -ln "unweight" -at "double";
	addAttr -ci true -k true -sn "brace" -ln "brace" -at "double";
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
	setAttr -k on ".sinkCm";
	setAttr -k on ".backCm";
	setAttr -k on ".shiftCm";
	setAttr -k on ".leanDeg";
	setAttr -k on ".yawDeg";
	setAttr -k on ".bankDeg";
	setAttr -k on ".roundDeg";
	setAttr -k on ".openCollarCm";
	setAttr -k on ".highCollarCm";
	setAttr -k on ".openingCm";
	setAttr -k on ".spreadCm";
	setAttr -k on ".rightFrontCm";
	setAttr -k on ".rightSideCm";
	setAttr -k on ".rightRiseCm";
	setAttr -k on ".leftFrontCm";
	setAttr -k on ".leftSideCm";
	setAttr -k on ".leftRiseCm";
	setAttr -k on ".crossDeg";
	setAttr -k on ".inclineDeg";
	setAttr -k on ".stepBackCm";
	setAttr -k on ".stepOpenCm";
	setAttr -k on ".stepTurnDeg";
	setAttr -k on ".flightCm";
	setAttr -k on ".pitchDeg";
	setAttr -k on ".unweight";
	setAttr -k on ".brace";
createNode lightLinker -s -n "lightLinker1";
	rename -uid "474D3FCB-F44E-8648-F3A5-F1AA49BC8414";
	setAttr -s 2 ".lnk";
	setAttr -s 2 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "28919E0A-024F-33C3-4DF5-8FBB8222CED0";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "22E9BC65-884B-893B-F083-75AE4C22306A";
createNode displayLayerManager -n "layerManager";
	rename -uid "2ECA7A6D-EF46-A9AC-2D3F-A2AA8080933E";
createNode displayLayer -n "defaultLayer";
	rename -uid "3DD40636-C046-B453-214B-F0B42EF29F15";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "8BCE8C04-544C-692E-867E-6ABF77F8E0EF";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "3101BE5D-E248-FA2E-23E5-BA986CC2F2AD";
	setAttr ".g" yes;
createNode animCurveTU -n "Nell_HighGuard_sinkCm";
	rename -uid "CAB31386-CD45-8E3E-787D-CAAFAB197BD0";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 5 1.65 12 5.84 20 8.36 26 7.72 31 7.5
		 37 7.55 45 6.32 54 1.42 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_HighGuard_backCm";
	rename -uid "DB4015FB-D941-EA88-B833-C696DFD51B57";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 7 1.1 15 3.84 25 4.77 31 4.36 42 3.81
		 53 0.49 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_shiftCm";
	rename -uid "03C1B1B5-2F4C-E15D-B6F1-FF94C8D505C2";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 6 -1.93 13 -3.42 22 -0.24 31 1.22 39 1.5
		 49 -0.93 57 -0.42 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_leanDeg";
	rename -uid "19EEADF6-0149-B8A8-8E76-EB993954D3CC";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 7 2.34 15 7.82 23 6.42 31 4.91 40 5.16
		 49 2.84 56 -0.32 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_yawDeg";
	rename -uid "6815323F-FF42-8261-EC6E-7DBE44610A02";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 8 -2.52 18 -7.37 26 -5.8 31 -5.2 40 -5.06
		 53 1.07 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_bankDeg";
	rename -uid "5CD8A133-CE4C-32C5-B404-3F88D21B9777";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 8 -1.15 19 -4.18 31 -3.25 39 -2.93 49 0.61
		 61 0;
	setAttr -s 7 ".kit[0:6]"  3 18 18 18 18 18 3;
	setAttr -s 7 ".kot[0:6]"  3 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_roundDeg";
	rename -uid "BD75B2A2-E840-C244-871C-58AB802C0358";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 9 4.68 19 7.79 31 5.14 44 4.96 54 1.87
		 61 0;
	setAttr -s 7 ".kit[0:6]"  3 18 18 18 18 18 3;
	setAttr -s 7 ".kot[0:6]"  3 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_openCollarCm";
	rename -uid "FAE5FDC8-894B-D790-F0FA-0B807E89A9C8";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 7 0.41 14 2.24 22 3.02 31 2.63 37 2.49
		 44 1.08 53 -0.31 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_highCollarCm";
	rename -uid "448AB8B1-1F4B-6F58-09AE-CABE0D29B835";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 6 0.48 13 2.84 24 5.01 31 4.67 38 4.44
		 46 2.79 56 -0.22 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_openingCm";
	rename -uid "4A8C00D1-184F-964F-406D-D78239A1BA61";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 8 4.1 15 8.07 24 3.79 31 0 39 2.1 44 5.31
		 53 1.97 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_spreadCm";
	rename -uid "0CB66CF7-1C42-53E0-0D8E-55A70CAE4AED";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 7 2.34 15 7.76 21 6.2 31 0 39 4.49 47 7.88
		 56 1.54 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_rightFrontCm";
	rename -uid "AA196A0E-D54D-D85D-0EF3-6EA10BADBB00";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 11 8.31 22 10.14 31 7.02 40 8.95 50 6.2
		 61 0;
	setAttr -s 7 ".kit[0:6]"  3 18 18 18 18 18 3;
	setAttr -s 7 ".kot[0:6]"  3 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_rightSideCm";
	rename -uid "C963BF28-EC47-BB62-F5B4-82A1B5DDFD51";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 9 13.32 19 33.12 27 41.17 31 42 41 40.04
		 51 19.17 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_rightRiseCm";
	rename -uid "9B3D3DEC-C04B-22E8-E270-35B835C1A8CD";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 10 -1.62 19 1.12 25 0.19 31 -0.53 39 -0.43
		 49 -2.17 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_leftFrontCm";
	rename -uid "A312D9BB-3E4B-87DC-220F-94AE5663758F";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 8 7.19 20 14.59 31 13.03 43 14.06 51 8.35
		 61 0;
	setAttr -s 7 ".kit[0:6]"  3 18 18 18 18 18 3;
	setAttr -s 7 ".kot[0:6]"  3 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_leftSideCm";
	rename -uid "E1266A1D-9549-DB10-B16E-608E7060F202";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 8 -5.22 15 -12.34 26 -20.54 31 -21 43 -18.71
		 51 -11.67 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_leftRiseCm";
	rename -uid "7C30CD43-864B-D10F-B806-DDAE719AC023";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 11 4.88 23 17.96 28 20.72 31 20.47 36 20.34
		 50 9.68 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_crossDeg";
	rename -uid "AEFFDE41-BE41-ABF0-857B-18B0DFA43430";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 7 -7.92 16 -31.43 24 -61.32 31 -70.65
		 38 -65.93 46 -40.04 54 -10.31 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_HighGuard_inclineDeg";
	rename -uid "05CDA64C-964E-4172-528D-EAAB62EEDBCA";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 10 -3.1 18 -0.9 25 2.7 31 4.08 39 2.23
		 49 -3.91 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_stepBackCm";
	rename -uid "E0F2A37A-DD4A-CB19-5CE8-F78818E95586";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 8 0 13 3.28 19 12.84 24 17.4 31 17.4
		 42 17.4 48 9.45 55 0 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_HighGuard_stepOpenCm";
	rename -uid "B582FB2E-0A44-3854-4905-39AC6F98AC93";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 8 0 14 2.85 20 6.4 24 6.9 31 6.9 42 6.9
		 49 4.51 55 0 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_HighGuard_stepTurnDeg";
	rename -uid "420A4FB6-434F-D5F8-E851-D9A2EBEBB524";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 8 0 14 3.1 19 8.96 24 10.4 31 10.4 42 10.4
		 49 6.6 55 0 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_HighGuard_flightCm";
	rename -uid "BACDBC56-8140-CF53-4E11-F7AFCDA1F227";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 14 ".ktv[0:13]"  1 0 5 0 8 1.19 14 3.55 20 2.31 24 1 27 0
		 31 0 39 0 42 0.93 48 3.24 55 0.98 58 0 61 0;
	setAttr -s 14 ".kit[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
	setAttr -s 14 ".kot[0:13]"  3 18 18 18 18 18 18 18 
		18 18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_pitchDeg";
	rename -uid "15237000-D441-9958-BF5A-7B8E9B048E9A";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 13 ".ktv[0:12]"  1 0 5 -0.74 12 -4.63 18 1.5 22 1.81 27 0
		 31 0 39 0 44 -3.5 49 -2.77 55 1.15 58 0 61 0;
	setAttr -s 13 ".kit[0:12]"  3 18 18 18 18 18 18 18 
		18 18 18 18 3;
	setAttr -s 13 ".kot[0:12]"  3 18 18 18 18 18 18 18 
		18 18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_unweight";
	rename -uid "E19DDB9B-1B48-40D7-8EB2-C9818B2BFA2F";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 0 6 0.82 11 1 16 0.95 22 0.6 28 0 31 0
		 34 0.14 40 0.96 50 1 55 0.78 61 0;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTU -n "Nell_HighGuard_brace";
	rename -uid "996799B2-7347-348E-2501-8B9194F0E283";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 15 0 21 0.22 25 0.71 29 1 31 1 34 0.73
		 41 0 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "BB59D190-7742-DB8C-B917-E390233265DD";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "600B5FC1-2647-DE30-D556-3A9518A63022";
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
connectAttr "Nell_HighGuard_sinkCm.o" "Nell_HighGuard.sinkCm";
connectAttr "Nell_HighGuard_backCm.o" "Nell_HighGuard.backCm";
connectAttr "Nell_HighGuard_shiftCm.o" "Nell_HighGuard.shiftCm";
connectAttr "Nell_HighGuard_leanDeg.o" "Nell_HighGuard.leanDeg";
connectAttr "Nell_HighGuard_yawDeg.o" "Nell_HighGuard.yawDeg";
connectAttr "Nell_HighGuard_bankDeg.o" "Nell_HighGuard.bankDeg";
connectAttr "Nell_HighGuard_roundDeg.o" "Nell_HighGuard.roundDeg";
connectAttr "Nell_HighGuard_openCollarCm.o" "Nell_HighGuard.openCollarCm";
connectAttr "Nell_HighGuard_highCollarCm.o" "Nell_HighGuard.highCollarCm";
connectAttr "Nell_HighGuard_openingCm.o" "Nell_HighGuard.openingCm";
connectAttr "Nell_HighGuard_spreadCm.o" "Nell_HighGuard.spreadCm";
connectAttr "Nell_HighGuard_rightFrontCm.o" "Nell_HighGuard.rightFrontCm";
connectAttr "Nell_HighGuard_rightSideCm.o" "Nell_HighGuard.rightSideCm";
connectAttr "Nell_HighGuard_rightRiseCm.o" "Nell_HighGuard.rightRiseCm";
connectAttr "Nell_HighGuard_leftFrontCm.o" "Nell_HighGuard.leftFrontCm";
connectAttr "Nell_HighGuard_leftSideCm.o" "Nell_HighGuard.leftSideCm";
connectAttr "Nell_HighGuard_leftRiseCm.o" "Nell_HighGuard.leftRiseCm";
connectAttr "Nell_HighGuard_crossDeg.o" "Nell_HighGuard.crossDeg";
connectAttr "Nell_HighGuard_inclineDeg.o" "Nell_HighGuard.inclineDeg";
connectAttr "Nell_HighGuard_stepBackCm.o" "Nell_HighGuard.stepBackCm";
connectAttr "Nell_HighGuard_stepOpenCm.o" "Nell_HighGuard.stepOpenCm";
connectAttr "Nell_HighGuard_stepTurnDeg.o" "Nell_HighGuard.stepTurnDeg";
connectAttr "Nell_HighGuard_flightCm.o" "Nell_HighGuard.flightCm";
connectAttr "Nell_HighGuard_pitchDeg.o" "Nell_HighGuard.pitchDeg";
connectAttr "Nell_HighGuard_unweight.o" "Nell_HighGuard.unweight";
connectAttr "Nell_HighGuard_brace.o" "Nell_HighGuard.brace";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
// End of NellHighGuard.ma
