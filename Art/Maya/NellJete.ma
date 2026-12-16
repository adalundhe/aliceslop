//Maya ASCII 2027ff03 scene
//Name: NellJete.ma
//Last modified: Tue, Dec 15, 2026 11:44:30 AM
//Codeset: UTF-8
requires maya "2027ff03";
currentUnit -l centimeter -a degree -t ntscf;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "80A7441D-AF42-2BD5-FFE0-F790AAC0FDC2";
createNode transform -s -n "persp";
	rename -uid "D5EEE867-154A-57C7-8019-898A33D1A224";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "6095C8E4-B14A-56D2-D82E-91A336894C10";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "5E98712F-ED4B-959A-379A-1787BD9B7C6C";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "F864BBDE-F040-FB3F-AA42-FE816077E17E";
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
	rename -uid "3D5AB813-DE44-539C-82FA-67B2E5896803";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "FF0F9770-4141-D86E-A2F7-68975CA6D831";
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
	rename -uid "0B561FE3-744B-2DE2-63C5-B3B921BC4D92";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "59FFC9D8-FB46-AEB4-84F0-F8ACA6E02B7A";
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
	rename -uid "965F7920-F74A-0746-DC97-7AB9D62FD651";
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
	rename -uid "9B2D4B6F-F640-795F-9ECE-DA8F76D8CEF0";
	setAttr -s 2 ".lnk";
	setAttr -s 2 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "CB05B169-8345-CC81-3CD2-F1B2AA212E53";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "668DD7F0-EC44-9829-2028-A7ADD9BAC146";
createNode displayLayerManager -n "layerManager";
	rename -uid "1F1AA7B7-7C40-A690-4D18-AB84C3AD3338";
createNode displayLayer -n "defaultLayer";
	rename -uid "0DDD8A2F-6A45-156C-828A-9E87220FE767";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "974BB978-4944-54B4-257B-4BAC35690B5F";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "FA5693A6-4040-F958-C039-EB96A61B8707";
	setAttr ".g" yes;
createNode animCurveTU -n "Nell_Jete_leadFrontCm";
	rename -uid "93EA5AEF-6A4F-CACE-ACEB-68A3855F2ADE";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 11 2 19 8 26 14.8 32 15.7 38 7.8 44 0
		 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_leadSideCm";
	rename -uid "5768BBE1-E64D-9549-2F9C-1F801A1BBDE7";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 12 15 18 30.5 22.5 43 26 32 29 19.5
		 32.5 16.8 35 19.6 41 38 52 0 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTU -n "Nell_Jete_foldFrontCm";
	rename -uid "76D5991F-D441-5007-398F-86BC18A2B7FB";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 14 -2 19 -11 25 -22.2 31 -24.6 36 -21.1
		 43 -4.7 50 0 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_foldSideCm";
	rename -uid "7CA483B1-984B-EB5C-5463-57BF6892252C";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 12 ".ktv[0:11]"  1 0 15 -31 19 -32 22 -17.2 26 12.2 29.5 32.3
		 32 34.4 34.5 32.4 38 8.5 42 -3.6 48 0 61 0;
	setAttr -s 12 ".kit[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
	setAttr -s 12 ".kot[0:11]"  3 18 18 18 18 18 18 18 
		18 18 18 3;
createNode animCurveTU -n "Nell_Jete_foldUpCm";
	rename -uid "2AE01136-3746-17CA-6E15-E6BA74E63B87";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 17 0 22 4.1 27 14.9 31 21 35 18.8 41 5.6
		 46 0 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_leadPointDeg";
	rename -uid "D7B88671-CA4D-CAA0-A8A9-9BB475442F1F";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 12 0 19 17 28 27 34 30 38 13 41 0 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_foldPointDeg";
	rename -uid "C8B3F052-3846-54BD-55F4-0BB1DBCB8286";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 17 0 22 22 29 33 35 35 41 14 45 0 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_foldOpenDeg";
	rename -uid "9644BF5F-034E-1C51-0DF1-DC8A2FB9A56B";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 13 0 23 9 30 24 34 22 41 7 46 0 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_inclineDeg";
	rename -uid "CD976F0F-CB4E-A2F2-832B-E6A54B1DCC9E";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 7.1 17 3.9 26 -1.45 31 -1.7 39 1.5
		 47 7.4 53 4.7 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode animCurveTU -n "Nell_Jete_bankDeg";
	rename -uid "42701374-0B42-0651-C14F-70A31F4E91D7";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 12 3.3 23 5.3 31 5.9 38 5.3 47 3.9 55 1.8
		 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_spotDeg";
	rename -uid "1C83D361-C54E-E9D9-E21E-83A1615B6061";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 8 8 16 20 25 26 34 24 43 17 53 4 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_turnDeg";
	rename -uid "4C6D2908-D349-EFDC-9896-14A5E83B2984";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 7 ".ktv[0:6]"  1 0 10 -3 19 3.8 29 8.2 37 7.2 50 1.5 61 0;
	setAttr -s 7 ".kit[0:6]"  3 18 18 18 18 18 3;
	setAttr -s 7 ".kot[0:6]"  3 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_leadArmCm";
	rename -uid "897FE413-924C-6D84-2381-1487E7B7A073";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 9 4.8 16 17.7 23 30.8 30.5 35.4 37 34.6
		 43 29.2 50 17.3 56 5.3 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Jete_leadHandCm";
	rename -uid "2CC1C205-344A-8C4B-9B01-C3AFC5206915";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 7 -2.1 15 10.5 22 31.5 29 42.2 35 41.2
		 41 34 48 22.5 56 5.3 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Jete_leadAheadCm";
	rename -uid "EEBE50AC-9B41-4F99-CCEE-09BDB747BCFC";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 8 ".ktv[0:7]"  1 0 10 6.9 17 10.8 28 4.1 35 2.8 46 10.3
		 53 7.1 61 0;
	setAttr -s 8 ".kit[0:7]"  3 18 18 18 18 18 18 3;
	setAttr -s 8 ".kot[0:7]"  3 18 18 18 18 18 18 3;
createNode animCurveTU -n "Nell_Jete_highArmCm";
	rename -uid "FCCC45E2-A940-C8BA-6280-58A43EBD84B3";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 10 ".ktv[0:9]"  1 0 9 3.9 17 15.3 24 21.5 32 17.9 38 16.5
		 45 15.3 51 11.4 56 5.1 61 0;
	setAttr -s 10 ".kit[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
	setAttr -s 10 ".kot[0:9]"  3 18 18 18 18 18 18 18 
		18 3;
createNode animCurveTU -n "Nell_Jete_highHandCm";
	rename -uid "C8AC5141-8940-C0C9-B058-9685B383E0F7";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 11 ".ktv[0:10]"  1 0 7 -3.2 15 6.8 21 32.1 28 62.8 34 76.6
		 38 75.9 42 68.8 50 37.5 57 8.4 61 0;
	setAttr -s 11 ".kit[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
	setAttr -s 11 ".kot[0:10]"  3 18 18 18 18 18 18 18 
		18 18 3;
createNode animCurveTU -n "Nell_Jete_highAheadCm";
	rename -uid "27FE47BF-4744-1682-2AA2-CC9705B88115";
	setAttr ".tan" 18;
	setAttr ".wgt" no;
	setAttr -s 9 ".ktv[0:8]"  1 0 9 -4.5 15 -11.4 23 -10.2 32 0.2 41 3.8
		 49 5 56 2.2 61 0;
	setAttr -s 9 ".kit[0:8]"  3 18 18 18 18 18 18 18 
		3;
	setAttr -s 9 ".kot[0:8]"  3 18 18 18 18 18 18 18 
		3;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "99C0A507-294F-8933-5720-6C90AA010932";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "DA266413-8345-5673-8A4D-A5881CB99941";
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
