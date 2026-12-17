//Maya ASCII 2027ff03 scene
//Name: TimberLoss.ma
//Last modified: Wed, Dec 16, 2026 10:28:03 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "6EA9EB03-4647-554B-38E9-C5B672C42227";
createNode transform -s -n "persp";
	rename -uid "AF1B5F11-314D-2E10-CFCC-65A748D4610A";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "1E0CFEA5-C64E-E9C1-0865-38B78A3F9DED";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "3588BE6A-E04E-A48A-5F99-66BDD4E4129A";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "D75D735B-CC43-E1A6-63FE-7AB9C0AEA17D";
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
	rename -uid "65B48C7C-C247-E338-A14A-31BADA6E86FF";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "26EBA05B-1242-5408-7814-6F97DA0C24B8";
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
	rename -uid "5C59C6B9-6F4B-5755-E093-F0B7C6BFD8EB";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "883376BA-0E44-7BB5-D36F-72831BD3C971";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "MaterialSillCubesCoupon";
	rename -uid "7C262FA2-D140-DC9E-E6D5-95B7AFDD473A";
	setAttr ".t" -type "double3" 0 -1.837 0 ;
createNode mesh -n "MaterialSillCubesCouponShape" -p "MaterialSillCubesCoupon";
	rename -uid "E9E2C950-9649-64BD-4761-049DA28D3FFB";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialLedgerFaultCoupon";
	rename -uid "70395425-014E-77B3-79AF-9AAD1F9C74CD";
	setAttr ".t" -type "double3" 95 -1.298 0 ;
createNode mesh -n "MaterialLedgerFaultCouponShape" -p "MaterialLedgerFaultCoupon";
	rename -uid "04DB7640-C242-44B4-CDAA-22BC8037A2FD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialCellarRiserCoupon";
	rename -uid "7095144A-C343-58F8-5E5F-F4A48A00B281";
	setAttr ".t" -type "double3" 190 -1.001 0 ;
createNode mesh -n "MaterialCellarRiserCouponShape" -p "MaterialCellarRiserCoupon";
	rename -uid "CFBE85EC-634C-8C97-4776-EC97EE1E7ECD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialCaskFootCoupon";
	rename -uid "92E3615A-594F-02C9-40B0-B189BE2A0EA7";
	setAttr ".t" -type "double3" 285 -1.111 0 ;
createNode mesh -n "MaterialCaskFootCouponShape" -p "MaterialCaskFootCoupon";
	rename -uid "F0CA41D6-154A-65D5-463B-40A0E8809D2D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialBleachedJoistCoupon";
	rename -uid "22A2AEAD-FE4F-603F-DCAD-00A6361BB0E7";
	setAttr ".t" -type "double3" 380 -1.1440000000000001 0 ;
createNode mesh -n "MaterialBleachedJoistCouponShape" -p "MaterialBleachedJoistCoupon";
	rename -uid "677F2EA4-4D48-EE68-08ED-4DB3DB851FBD";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialPaleBeechCoupon";
	rename -uid "8C57D41E-684E-90B8-B23A-B1AC13C518CE";
	setAttr ".t" -type "double3" 475 -1.617 0 ;
createNode mesh -n "MaterialPaleBeechCouponShape" -p "MaterialPaleBeechCoupon";
	rename -uid "C8CD836B-8841-79F0-88BE-E3A97591814E";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialBastRagCoupon";
	rename -uid "7E17D915-CA4B-77AE-4F91-E692A22FF020";
	setAttr ".t" -type "double3" 0 -0.385 58 ;
createNode mesh -n "MaterialBastRagCouponShape" -p "MaterialBastRagCoupon";
	rename -uid "F3143040-9F40-421E-EF60-898CBF83C07D";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialMapleLineCoupon";
	rename -uid "7B95FEE7-FF43-366E-12B0-FCA7429F8EC8";
	setAttr ".t" -type "double3" 95 -1.8039999999999998 58 ;
createNode mesh -n "MaterialMapleLineCouponShape" -p "MaterialMapleLineCoupon";
	rename -uid "14C3AC9C-8740-F2BA-EEB4-82AAFA8C74BE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "MaterialSycamoreVeilCoupon";
	rename -uid "CC3467AC-2B44-DC53-E749-258E6BB454ED";
	setAttr ".t" -type "double3" 190 -1.078 58 ;
createNode mesh -n "MaterialSycamoreVeilCouponShape" -p "MaterialSycamoreVeilCoupon";
	rename -uid "CD7B50D5-334E-0419-8633-1EB753386BA0";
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
	rename -uid "F613EC98-7D46-7236-9EFF-75ABF2E442F1";
	setAttr -s 11 ".lnk";
	setAttr -s 11 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "E4903BD9-9340-75DC-E066-0ABF353F1A1C";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "11BBBBAB-7D49-FB81-BDD9-A8A7C96DCC17";
createNode displayLayerManager -n "layerManager";
	rename -uid "49CA1CBF-AA45-D39A-502D-54AB57A37EB6";
createNode displayLayer -n "defaultLayer";
	rename -uid "141827CE-CB40-11F0-B91D-EDB6CA09A18D";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "C91695D0-9D45-99B1-6C44-B78E6F54A46C";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "99A71896-5B47-9447-99FA-3C82A6A1B2E9";
	setAttr ".g" yes;
createNode ramp -n "MaterialSillCubesBreadth";
	rename -uid "AC656B92-0A45-6A75-19F5-6CBC58440130";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSillCubesBreadthFrame";
	rename -uid "4A1B203E-124A-6E06-B839-A4A15EBA54EB";
createNode ramp -n "MaterialSillCubesLength";
	rename -uid "326E9044-274F-ED87-1AAE-C79DA28BBAE7";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSillCubesLengthFrame";
	rename -uid "C78705AA-484A-4803-1698-7A8CD2F4C6B6";
createNode noise -n "MaterialSillCubesColourCloud";
	rename -uid "14CE2317-5F41-92FD-255B-BFBFA2EC9CCF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 4;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSillCubesColourCloudMatrix";
	rename -uid "A6E3A5F5-6C4D-FD91-B794-8AB1FA0A6CD0";
	setAttr ".of" -type "float2" 0.48616028 0.21096802 ;
createNode noise -n "MaterialSillCubesVelour";
	rename -uid "7DDCFAF9-2942-027C-D885-52953A320345";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSillCubesVelourMatrix";
	rename -uid "773DEF50-7E46-2DD1-359B-E79E86397999";
	setAttr ".re" -type "float2" 13 11 ;
	setAttr ".of" -type "float2" 0.0056152344 0.78018188 ;
createNode noise -n "MaterialSillCubesFinalTooth";
	rename -uid "B8B3EAA8-CB44-9881-07AD-7084E194A05B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSillCubesFinalToothMatrix";
	rename -uid "BB0E56FC-E644-DA90-0471-00A661EEC8E2";
	setAttr ".re" -type "float2" 253 268 ;
	setAttr ".of" -type "float2" 0.73994446 0.75682068 ;
createNode noise -n "MaterialSillCubesWoodRuns";
	rename -uid "DA38C669-2245-68C6-EFA3-11B0C6A7A434";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSillCubesWoodRunsMatrix";
	rename -uid "B3AF8F23-7349-FDA8-FFA5-FD90C674B097";
	setAttr ".re" -type "float2" 68 5 ;
	setAttr ".of" -type "float2" 0.40586853 0.54161072 ;
	setAttr ".r" 2;
createNode noise -n "MaterialSillCubesSkips";
	rename -uid "79528D5D-C94A-B90A-F17F-72ACF8194571";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 4;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSillCubesSkipsMatrix";
	rename -uid "DFC94E12-B349-0028-72EB-38B2E8A4FE3C";
	setAttr ".re" -type "float2" 73 4 ;
	setAttr ".of" -type "float2" 0.14520264 0.40646362 ;
	setAttr ".r" 2;
createNode noise -n "MaterialSillCubesKnotRotation";
	rename -uid "48468E90-2141-5E39-0366-FBB2571C76DD";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSillCubesKnotRotationMatrix";
	rename -uid "F5C44013-1047-17AA-94C9-3F9221E8A71B";
	setAttr ".re" -type "float2" 5 2 ;
	setAttr ".of" -type "float2" 0.85998535 0.24981689 ;
createNode plusMinusAverage -n "MaterialSillCubesVerticalWander";
	rename -uid "2531AF0C-1E43-878C-E0E8-BDA618FEC269";
	setAttr -s 4 ".i1[3]"  -0.043680001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSillCubesVerticalWander0";
	rename -uid "BFCD94C7-E245-E0CE-C27E-7B885B8DB974";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesVerticalWander1";
	rename -uid "AC9DF6BB-5340-E8B6-D2B6-35BD2B81C57D";
	setAttr ".i2" 0.07728;
createNode multDL -n "MaterialSillCubesVerticalWander2";
	rename -uid "3BA87C84-724E-E2A9-181F-44BF176675FF";
	setAttr ".i2" 0.01008;
createNode plusMinusAverage -n "MaterialSillCubesCrossBreak";
	rename -uid "912AECA5-574E-E348-939F-72B165746E90";
	setAttr -s 4 ".i1[3]"  -0.02856;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSillCubesCrossBreak0";
	rename -uid "A4089AB2-834E-34B5-B67E-B3AD582AD740";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesCrossBreak1";
	rename -uid "A30308E0-6741-BF27-4106-3D87EEC5EDFB";
	setAttr ".i2" 0.04956;
createNode multDL -n "MaterialSillCubesCrossBreak2";
	rename -uid "33FE46E9-2449-03E4-9565-3DBD2DAEE43F";
	setAttr ".i2" 0.00756;
createNode clamp -n "MaterialSillCubesEarlywoodLimit";
	rename -uid "92F5464E-A74D-8C1F-C702-478547D25B61";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesEarlywood";
	rename -uid "6EDB0ECC-EF4E-5A6F-8B05-5383A00B001C";
	setAttr ".in" 2;
	setAttr -s 82 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.012823746539652348;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.021127184852957726;
	setAttr ".cel[2].ec" -type "float3" 0.70879656 0.70879656 0.70879656 ;
	setAttr ".cel[3].ep" 0.024254452437162399;
	setAttr ".cel[3].ec" -type "float3" 0.9450621 0.9450621 0.9450621 ;
	setAttr ".cel[4].ep" 0.027920905500650406;
	setAttr ".cel[4].ec" -type "float3" 0.60483974 0.60483974 0.60483974 ;
	setAttr ".cel[5].ep" 0.03687136247754097;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.086045846343040466;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.094677850604057312;
	setAttr ".cel[7].ec" -type "float3" 0.56491685 0.56491685 0.56491685 ;
	setAttr ".cel[8].ep" 0.097928859293460846;
	setAttr ".cel[8].ec" -type "float3" 0.75322247 0.75322247 0.75322247 ;
	setAttr ".cel[9].ep" 0.10174039751291275;
	setAttr ".cel[9].ec" -type "float3" 0.4820624 0.4820624 0.4820624 ;
	setAttr ".cel[10].ep" 0.11104502528905869;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.14667700231075287;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.15474915504455566;
	setAttr ".cel[12].ec" -type "float3" 0.56857854 0.56857854 0.56857854 ;
	setAttr ".cel[13].ep" 0.15778931975364685;
	setAttr ".cel[13].ec" -type "float3" 0.75810474 0.75810474 0.75810474 ;
	setAttr ".cel[14].ep" 0.16135364770889282;
	setAttr ".cel[14].ec" -type "float3" 0.48518702 0.48518702 0.48518702 ;
	setAttr ".cel[15].ep" 0.17005479335784912;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.19719614088535309;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.20654156804084778;
	setAttr ".cel[17].ec" -type "float3" 0.72445667 0.72445667 0.72445667 ;
	setAttr ".cel[18].ep" 0.21006128191947937;
	setAttr ".cel[18].ec" -type "float3" 0.96594226 0.96594226 0.96594226 ;
	setAttr ".cel[19].ep" 0.21418784558773041;
	setAttr ".cel[19].ec" -type "float3" 0.61820304 0.61820304 0.61820304 ;
	setAttr ".cel[20].ep" 0.22426149249076843;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.25899997353553772;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.26843035221099854;
	setAttr ".cel[22].ec" -type "float3" 0.6447919 0.6447919 0.6447919 ;
	setAttr ".cel[23].ep" 0.27198204398155212;
	setAttr ".cel[23].ec" -type "float3" 0.85972255 0.85972255 0.85972255 ;
	setAttr ".cel[24].ep" 0.27614611387252808;
	setAttr ".cel[24].ec" -type "float3" 0.5502224 0.5502224 0.5502224 ;
	setAttr ".cel[25].ep" 0.28631132841110229;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.33912616968154907;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.34772545099258423;
	setAttr ".cel[27].ec" -type "float3" 0.70032966 0.70032966 0.70032966 ;
	setAttr ".cel[28].ep" 0.35096412897109985;
	setAttr ".cel[28].ec" -type "float3" 0.93377286 0.93377286 0.93377286 ;
	setAttr ".cel[29].ep" 0.35476124286651611;
	setAttr ".cel[29].ec" -type "float3" 0.59761465 0.59761465 0.59761465 ;
	setAttr ".cel[30].ep" 0.36403056979179382;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.39406439661979675;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.4017806351184845;
	setAttr ".cel[32].ec" -type "float3" 0.70908111 0.70908111 0.70908111 ;
	setAttr ".cel[33].ep" 0.40468677878379822;
	setAttr ".cel[33].ec" -type "float3" 0.94544148 0.94544148 0.94544148 ;
	setAttr ".cel[34].ep" 0.40809395909309387;
	setAttr ".cel[34].ec" -type "float3" 0.60508257 0.60508257 0.60508257 ;
	setAttr ".cel[35].ep" 0.41641145944595337;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.46833235025405884;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.47637471556663513;
	setAttr ".cel[37].ec" -type "float3" 0.54336894 0.54336894 0.54336894 ;
	setAttr ".cel[38].ep" 0.47940367460250854;
	setAttr ".cel[38].ec" -type "float3" 0.72449189 0.72449189 0.72449189 ;
	setAttr ".cel[39].ep" 0.48295485973358154;
	setAttr ".cel[39].ec" -type "float3" 0.46367481 0.46367481 0.46367481 ;
	setAttr ".cel[40].ep" 0.49162390828132629;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.52096039056777954;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.53028011322021484;
	setAttr ".cel[42].ec" -type "float3" 0.72642046 0.72642046 0.72642046 ;
	setAttr ".cel[43].ep" 0.53379011154174805;
	setAttr ".cel[43].ec" -type "float3" 0.96856058 0.96856058 0.96856058 ;
	setAttr ".cel[44].ep" 0.53790533542633057;
	setAttr ".cel[44].ec" -type "float3" 0.61987877 0.61987877 0.61987877 ;
	setAttr ".cel[45].ep" 0.54795122146606445;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.58620554208755493;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.59480369091033936;
	setAttr ".cel[47].ec" -type "float3" 0.51623428 0.51623428 0.51623428 ;
	setAttr ".cel[48].ep" 0.59804189205169678;
	setAttr ".cel[48].ec" -type "float3" 0.68831241 0.68831241 0.68831241 ;
	setAttr ".cel[49].ep" 0.60183846950531006;
	setAttr ".cel[49].ec" -type "float3" 0.44051993 0.44051993 0.44051993 ;
	setAttr ".cel[50].ep" 0.61110657453536987;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.63707762956619263;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.64462500810623169;
	setAttr ".cel[52].ec" -type "float3" 0.56315517 0.56315517 0.56315517 ;
	setAttr ".cel[53].ep" 0.64746755361557007;
	setAttr ".cel[53].ec" -type "float3" 0.75087351 0.75087351 0.75087351 ;
	setAttr ".cel[54].ep" 0.65080010890960693;
	setAttr ".cel[54].ec" -type "float3" 0.48055905 0.48055905 0.48055905 ;
	setAttr ".cel[55].ep" 0.65893560647964478;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.70871317386627197;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.71714496612548828;
	setAttr ".cel[57].ec" -type "float3" 0.65959013 0.65959013 0.65959013 ;
	setAttr ".cel[58].ep" 0.72032058238983154;
	setAttr ".cel[58].ec" -type "float3" 0.87945354 0.87945354 0.87945354 ;
	setAttr ".cel[59].ep" 0.72404372692108154;
	setAttr ".cel[59].ec" -type "float3" 0.56285024 0.56285024 0.56285024 ;
	setAttr ".cel[60].ep" 0.73313260078430176;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.76487922668457031;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.77390319108963013;
	setAttr ".cel[62].ec" -type "float3" 0.6713323 0.6713323 0.6713323 ;
	setAttr ".cel[63].ep" 0.77730178833007812;
	setAttr ".cel[63].ec" -type "float3" 0.89510977 0.89510977 0.89510977 ;
	setAttr ".cel[64].ep" 0.78128635883331299;
	setAttr ".cel[64].ec" -type "float3" 0.57287025 0.57287025 0.57287025 ;
	setAttr ".cel[65].ep" 0.79101347923278809;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.83189791440963745;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.84068650007247925;
	setAttr ".cel[67].ec" -type "float3" 0.52475744 0.52475744 0.52475744 ;
	setAttr ".cel[68].ep" 0.84399652481079102;
	setAttr ".cel[68].ec" -type "float3" 0.69967657 0.69967657 0.69967657 ;
	setAttr ".cel[69].ep" 0.84787720441818237;
	setAttr ".cel[69].ec" -type "float3" 0.44779301 0.44779301 0.44779301 ;
	setAttr ".cel[70].ep" 0.85735070705413818;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.88784575462341309;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.89533668756484985;
	setAttr ".cel[72].ec" -type "float3" 0.70867372 0.70867372 0.70867372 ;
	setAttr ".cel[73].ep" 0.89815795421600342;
	setAttr ".cel[73].ec" -type "float3" 0.94489831 0.94489831 0.94489831 ;
	setAttr ".cel[74].ep" 0.90146565437316895;
	setAttr ".cel[74].ec" -type "float3" 0.6047349 0.6047349 0.6047349 ;
	setAttr ".cel[75].ep" 0.90954035520553589;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.96200388669967651;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.97071897983551025;
	setAttr ".cel[77].ec" -type "float3" 0.67491776 0.67491776 0.67491776 ;
	setAttr ".cel[78].ep" 0.97400128841400146;
	setAttr ".cel[78].ec" -type "float3" 0.89989036 0.89989036 0.89989036 ;
	setAttr ".cel[79].ep" 0.97784948348999023;
	setAttr ".cel[79].ec" -type "float3" 0.57592982 0.57592982 0.57592982 ;
	setAttr ".cel[80].ep" 0.98724371194839478;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 1;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialSillCubesSoftPatchX";
	rename -uid "5268B1D4-B449-5841-1B84-9CB3C9B69A95";
	setAttr -s 3 ".i1[2]"  -0.12394258;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesSoftPatchX0";
	rename -uid "142EEC4F-A94F-45CC-22FB-388A147ED7E5";
	setAttr ".i2" 1.3396659879612545;
createNode multDL -n "MaterialSillCubesSoftPatchX1";
	rename -uid "76E6CC44-9347-84FF-38D9-07BAEB66462D";
	setAttr ".i2" 0.046782167161529449;
createNode plusMinusAverage -n "MaterialSillCubesSoftPatchY";
	rename -uid "2F6BD672-0140-7E7B-EE66-739816F8B2E7";
	setAttr -s 3 ".i1[2]"  -0.67829651;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesSoftPatchY0";
	rename -uid "83D533F6-404E-13A4-E7F0-8FB6C72DD548";
	setAttr ".i2" -0.050360024101733007;
createNode multDL -n "MaterialSillCubesSoftPatchY1";
	rename -uid "E8A3E7F0-914A-F9D1-9622-A9ABE82F1648";
	setAttr ".i2" 1.4421224055109607;
createNode multDL -n "MaterialSillCubesSoftPatchUU";
	rename -uid "7454D452-5347-FBD1-8111-3C9CA7D4FE3B";
createNode multDL -n "MaterialSillCubesSoftPatchVV";
	rename -uid "E3930026-7245-E175-6835-87995CD5CC69";
createNode plusMinusAverage -n "MaterialSillCubesSoftPatchRadius";
	rename -uid "769EA7D4-0246-05CF-88B2-CAB35FED5775";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesSoftPatchRadius0";
	rename -uid "DB401100-4644-33F8-7DD0-8287F5F31933";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesSoftPatchRadius1";
	rename -uid "34F5ED1D-EF44-20DF-569F-94817C9ED551";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSillCubesBoundary";
	rename -uid "9FFC12D4-FD44-3DF8-727D-65A173FAE851";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSillCubesBoundary0";
	rename -uid "EE4BADCF-A54D-1262-9595-12A1366673C0";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialSillCubesBoundary1";
	rename -uid "F26C8851-F748-1B22-C9A9-F1AFB9C98C7E";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialSillCubesBoundary2";
	rename -uid "EEAF280D-2C4A-4AAF-EDC1-BAA1E9E31253";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialSillCubesDisintegratedLimit";
	rename -uid "1CFE8E69-554E-3319-D7EB-BBABF8036D14";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesDisintegrated";
	rename -uid "B2E0CD85-D64D-008F-A3D7-398CCC4F5546";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialSillCubesCarpentry";
	rename -uid "B33DFCA6-2240-D5A6-3712-BE826D76B04C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSillCubesCarpentry0";
	rename -uid "7A995B34-8A4A-6FC6-051E-E2A5A72D79D9";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialSillCubesCarpentry1";
	rename -uid "2626D9D7-BC41-557D-260E-F295E45F4FCA";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialSillCubesCarpentry2";
	rename -uid "2CA5953A-AD4B-0AF2-A5A3-BEA10627E91B";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialSillCubesCarpentry3";
	rename -uid "E1A186CD-0148-1CE0-363A-27B179E857AC";
	setAttr ".i2" 0.17;
createNode clamp -n "MaterialSillCubesLongFractureLimit";
	rename -uid "9A03B55D-8E4F-68D3-753D-F3B23296322D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesLongFracture";
	rename -uid "CA577B01-3C4E-B005-103F-958A3CF21BA1";
	setAttr ".in" 2;
	setAttr -s 42 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.045163005590438843;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.06016877293586731;
	setAttr ".cel[2].ec" -type "float3" 0.54336327 0.54336327 0.54336327 ;
	setAttr ".cel[3].ep" 0.065820299088954926;
	setAttr ".cel[3].ec" -type "float3" 0.72448432 0.72448432 0.72448432 ;
	setAttr ".cel[4].ep" 0.072446219623088837;
	setAttr ".cel[4].ec" -type "float3" 0.46366999 0.46366999 0.46366999 ;
	setAttr ".cel[5].ep" 0.088621266186237335;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.17380262911319733;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.18742324411869049;
	setAttr ".cel[7].ec" -type "float3" 0.57834178 0.57834178 0.57834178 ;
	setAttr ".cel[8].ep" 0.19255310297012329;
	setAttr ".cel[8].ec" -type "float3" 0.7711224 0.7711224 0.7711224 ;
	setAttr ".cel[9].ep" 0.19856740534305573;
	setAttr ".cel[9].ec" -type "float3" 0.49351832 0.49351832 0.49351832 ;
	setAttr ".cel[10].ep" 0.21324937045574188;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.28774380683898926;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.29646420478820801;
	setAttr ".cel[12].ec" -type "float3" 0.66786855 0.66786855 0.66786855 ;
	setAttr ".cel[13].ep" 0.29974851012229919;
	setAttr ".cel[13].ec" -type "float3" 0.89049143 0.89049143 0.89049143 ;
	setAttr ".cel[14].ep" 0.30359908938407898;
	setAttr ".cel[14].ec" -type "float3" 0.56991452 0.56991452 0.56991452 ;
	setAttr ".cel[15].ep" 0.31299901008605957;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.42864599823951721;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.44297289848327637;
	setAttr ".cel[17].ec" -type "float3" 0.65415829 0.65415829 0.65415829 ;
	setAttr ".cel[18].ep" 0.44836875796318054;
	setAttr ".cel[18].ec" -type "float3" 0.8722111 0.8722111 0.8722111 ;
	setAttr ".cel[19].ep" 0.45469492673873901;
	setAttr ".cel[19].ec" -type "float3" 0.55821508 0.55821508 0.55821508 ;
	setAttr ".cel[20].ep" 0.47013822197914124;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.56591302156448364;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.57809370756149292;
	setAttr ".cel[22].ec" -type "float3" 0.61679465 0.61679465 0.61679465 ;
	setAttr ".cel[23].ep" 0.58268123865127563;
	setAttr ".cel[23].ec" -type "float3" 0.82239288 0.82239288 0.82239288 ;
	setAttr ".cel[24].ep" 0.58805972337722778;
	setAttr ".cel[24].ec" -type "float3" 0.52633142 0.52633142 0.52633142 ;
	setAttr ".cel[25].ep" 0.60118955373764038;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.70039010047912598;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.71042144298553467;
	setAttr ".cel[27].ec" -type "float3" 0.56353748 0.56353748 0.56353748 ;
	setAttr ".cel[28].ep" 0.7141994833946228;
	setAttr ".cel[28].ec" -type "float3" 0.7513833 0.7513833 0.7513833 ;
	setAttr ".cel[29].ep" 0.71862888336181641;
	setAttr ".cel[29].ec" -type "float3" 0.48088533 0.48088533 0.48088533 ;
	setAttr ".cel[30].ep" 0.72944188117980957;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.77547919750213623;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.78992635011672974;
	setAttr ".cel[32].ec" -type "float3" 0.52019352 0.52019352 0.52019352 ;
	setAttr ".cel[33].ep" 0.79536741971969604;
	setAttr ".cel[33].ec" -type "float3" 0.69359136 0.69359136 0.69359136 ;
	setAttr ".cel[34].ep" 0.80174672603607178;
	setAttr ".cel[34].ec" -type "float3" 0.44389847 0.44389847 0.44389847 ;
	setAttr ".cel[35].ep" 0.81731957197189331;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.93392932415008545;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.94370800256729126;
	setAttr ".cel[37].ec" -type "float3" 0.56633919 0.56633919 0.56633919 ;
	setAttr ".cel[38].ep" 0.9473908543586731;
	setAttr ".cel[38].ec" -type "float3" 0.75511891 0.75511891 0.75511891 ;
	setAttr ".cel[39].ep" 0.95170867443084717;
	setAttr ".cel[39].ec" -type "float3" 0.4832761 0.4832761 0.4832761 ;
	setAttr ".cel[40].ep" 0.96224933862686157;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 1;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialSillCubesShortFractureLimit";
	rename -uid "EFFA98B8-1845-8E65-2EB3-8F8A6927A02D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesShortFracture";
	rename -uid "88711052-9440-ED07-FD5F-F299BE91A625";
	setAttr ".in" 2;
	setAttr -s 57 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.043982356786727905;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.049548298120498657;
	setAttr ".cel[2].ec" -type "float3" 0.63002229 0.63002229 0.63002229 ;
	setAttr ".cel[3].ep" 0.051644563674926758;
	setAttr ".cel[3].ec" -type "float3" 0.84002972 0.84002972 0.84002972 ;
	setAttr ".cel[4].ep" 0.054102253168821335;
	setAttr ".cel[4].ec" -type "float3" 0.53761899 0.53761899 0.53761899 ;
	setAttr ".cel[5].ep" 0.060101903975009918;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.1279902458190918;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.13446886837482452;
	setAttr ".cel[7].ec" -type "float3" 0.58370817 0.58370817 0.58370817 ;
	setAttr ".cel[8].ep" 0.13690885901451111;
	setAttr ".cel[8].ec" -type "float3" 0.77827758 0.77827758 0.77827758 ;
	setAttr ".cel[9].ep" 0.13976955413818359;
	setAttr ".cel[9].ec" -type "float3" 0.49809763 0.49809763 0.49809763 ;
	setAttr ".cel[10].ep" 0.14675299823284149;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.23003284633159637;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.23786868155002594;
	setAttr ".cel[12].ec" -type "float3" 0.54782349 0.54782349 0.54782349 ;
	setAttr ".cel[13].ep" 0.24081984162330627;
	setAttr ".cel[13].ec" -type "float3" 0.73043132 0.73043132 0.73043132 ;
	setAttr ".cel[14].ep" 0.24427981674671173;
	setAttr ".cel[14].ec" -type "float3" 0.46747604 0.46747604 0.46747604 ;
	setAttr ".cel[15].ep" 0.2527262270450592;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.30686384439468384;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.31469681859016418;
	setAttr ".cel[17].ec" -type "float3" 0.51811904 0.51811904 0.51811904 ;
	setAttr ".cel[18].ep" 0.31764689087867737;
	setAttr ".cel[18].ec" -type "float3" 0.6908254 0.6908254 0.6908254 ;
	setAttr ".cel[19].ep" 0.32110562920570374;
	setAttr ".cel[19].ec" -type "float3" 0.44212824 0.44212824 0.44212824 ;
	setAttr ".cel[20].ep" 0.32954895496368408;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.38463863730430603;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.39379051327705383;
	setAttr ".cel[22].ec" -type "float3" 0.56482017 0.56482017 0.56482017 ;
	setAttr ".cel[23].ep" 0.39723730087280273;
	setAttr ".cel[23].ec" -type "float3" 0.7530936 0.7530936 0.7530936 ;
	setAttr ".cel[24].ep" 0.40127840638160706;
	setAttr ".cel[24].ec" -type "float3" 0.48197988 0.48197988 0.48197988 ;
	setAttr ".cel[25].ep" 0.41114342212677002;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.48983108997344971;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.49928629398345947;
	setAttr ".cel[27].ec" -type "float3" 0.56849813 0.56849813 0.56849813 ;
	setAttr ".cel[28].ep" 0.50284731388092041;
	setAttr ".cel[28].ec" -type "float3" 0.75799751 0.75799751 0.75799751 ;
	setAttr ".cel[29].ep" 0.50702238082885742;
	setAttr ".cel[29].ec" -type "float3" 0.48511842 0.48511842 0.48511842 ;
	setAttr ".cel[30].ep" 0.51721435785293579;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.56686693429946899;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.57541513442993164;
	setAttr ".cel[32].ec" -type "float3" 0.51150274 0.51150274 0.51150274 ;
	setAttr ".cel[33].ep" 0.57863456010818481;
	setAttr ".cel[33].ec" -type "float3" 0.68200362 0.68200362 0.68200362 ;
	setAttr ".cel[34].ep" 0.5824090838432312;
	setAttr ".cel[34].ec" -type "float3" 0.43648231 0.43648231 0.43648231 ;
	setAttr ".cel[35].ep" 0.59162336587905884;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.66316133737564087;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.67248183488845825;
	setAttr ".cel[37].ec" -type "float3" 0.70016026 0.70016026 0.70016026 ;
	setAttr ".cel[38].ep" 0.67599213123321533;
	setAttr ".cel[38].ec" -type "float3" 0.93354702 0.93354702 0.93354702 ;
	setAttr ".cel[39].ep" 0.68010765314102173;
	setAttr ".cel[39].ec" -type "float3" 0.5974701 0.5974701 0.5974701 ;
	setAttr ".cel[40].ep" 0.69015437364578247;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.75730937719345093;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.76614499092102051;
	setAttr ".cel[42].ec" -type "float3" 0.63882488 0.63882488 0.63882488 ;
	setAttr ".cel[43].ep" 0.76947271823883057;
	setAttr ".cel[43].ec" -type "float3" 0.85176653 0.85176653 0.85176653 ;
	setAttr ".cel[44].ep" 0.77337414026260376;
	setAttr ".cel[44].ec" -type "float3" 0.54513055 0.54513055 0.54513055 ;
	setAttr ".cel[45].ep" 0.78289824724197388;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.85160046815872192;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.85899960994720459;
	setAttr ".cel[47].ec" -type "float3" 0.68857974 0.68857974 0.68857974 ;
	setAttr ".cel[48].ep" 0.86178630590438843;
	setAttr ".cel[48].ec" -type "float3" 0.91810632 0.91810632 0.91810632 ;
	setAttr ".cel[49].ep" 0.86505341529846191;
	setAttr ".cel[49].ec" -type "float3" 0.58758801 0.58758801 0.58758801 ;
	setAttr ".cel[50].ep" 0.87302911281585693;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.95320892333984375;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.95931822061538696;
	setAttr ".cel[52].ec" -type "float3" 0.6101476 0.6101476 0.6101476 ;
	setAttr ".cel[53].ep" 0.96161913871765137;
	setAttr ".cel[53].ec" -type "float3" 0.81353015 0.81353015 0.81353015 ;
	setAttr ".cel[54].ep" 0.964316725730896;
	setAttr ".cel[54].ec" -type "float3" 0.52065927 0.52065927 0.52065927 ;
	setAttr ".cel[55].ep" 0.97090208530426025;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 1;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialSillCubesArrestedLimit";
	rename -uid "6FFEFBA6-174A-719D-BDC0-8DB6A3956FF4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesArrested";
	rename -uid "F0D42E82-2545-4355-4773-93AC65BBD141";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.46000000834465027;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialSillCubesBrittle";
	rename -uid "4CE5F7BF-FA4A-30B0-BC75-26AF5D3A5B7A";
createNode max -n "MaterialSillCubesBrittleLines";
	rename -uid "5C2F5678-D24C-6A88-E6BF-94BB917920D9";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode clamp -n "MaterialSillCubesLipsLimit";
	rename -uid "590C8A53-6341-9887-2C1B-27ABC5AFC4EB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesLips";
	rename -uid "B0B10400-E249-1AA7-5776-EBB3E41B284F";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.16699999570846558;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[3].ep" 0.56999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialSillCubesCore";
	rename -uid "A6ADB96F-3742-2838-A61C-A78908B7C230";
	setAttr -s 5 ".i1[4]"  0.17;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSillCubesCore0";
	rename -uid "D7EBEB1C-E243-EAC5-86DD-62A9F315DC9C";
	setAttr ".i2" 0.54;
createNode multDL -n "MaterialSillCubesCore1";
	rename -uid "A030A58A-9D43-A3C3-793C-F5A6F651F846";
	setAttr ".i2" -0.5;
createNode multDL -n "MaterialSillCubesCore2";
	rename -uid "E4081FCC-1743-07EA-9610-63B7BF3EBB23";
	setAttr ".i2" 0.117;
createNode multDL -n "MaterialSillCubesCore3";
	rename -uid "58C01386-8041-4D16-1D06-CD93C1B5033B";
	setAttr ".i2" 0.084;
createNode plusMinusAverage -n "MaterialSillCubesUnseated";
	rename -uid "3286FBF8-7941-9842-52BC-568C8DB6BACF";
	setAttr -s 5 ".i1[4]"  0.51999998;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSillCubesUnseated0";
	rename -uid "CB01008E-B848-8954-7485-0E86272BFE31";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialSillCubesUnseated1";
	rename -uid "A73CFD13-2640-0C08-93E5-9FA2159ED9C7";
	setAttr ".i2" -0.59;
createNode multDL -n "MaterialSillCubesUnseated2";
	rename -uid "1457A1A8-8A46-7B2D-24F6-DBA8EC28EBCD";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSillCubesUnseated3";
	rename -uid "7EFBD5F2-9141-B6EC-801F-26850F2ABB9D";
	setAttr ".i2" 0.061;
createNode plusMinusAverage -n "MaterialSillCubesPoles";
	rename -uid "E01B45DF-D640-BDF3-35E4-9A96C4CAFB24";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSillCubesPoles0";
	rename -uid "089FA1F9-6A45-7198-2486-6F8AA26135F2";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialSillCubesPoles1";
	rename -uid "E492C762-E749-1529-511F-F19E363B113C";
	setAttr ".i2" 0.16;
createNode multDL -n "MaterialSillCubesPoles2";
	rename -uid "7A4A19FD-7D45-FF57-197F-B6804717D1C2";
	setAttr ".i2" 0.43;
createNode plusMinusAverage -n "MaterialSillCubesOldBoard";
	rename -uid "8D9D1D21-594C-2370-77CF-04B6679590FB";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialSillCubesOldBoard0";
	rename -uid "0E1038C6-4040-4635-E7E7-C698784574E9";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialSillCubesFibres";
	rename -uid "1281E4B5-4542-6050-978D-438498579471";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesFibres0";
	rename -uid "57876B41-BB4B-B816-C03C-C4BD915D24BF";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialSillCubesFibres1";
	rename -uid "1ADDEAF7-F24C-7147-9EBF-E6A45C3FE96F";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialSillCubesStainDifference";
	rename -uid "AF1D7639-4742-39AC-A943-A0B0E781E63F";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesStainDifference0";
	rename -uid "70BD0910-714F-CB8F-512A-C7AD9D3A12CB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesStainDifference1";
	rename -uid "3CABECD8-764F-F8DC-7F74-7D9B3DC65A6A";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSillCubesStainAmount";
	rename -uid "D65AA942-F54E-86F8-B746-1D8124495733";
createNode plusMinusAverage -n "MaterialSillCubesStain";
	rename -uid "0920EDCF-CF42-48AF-EB46-3C8BA1A58CC2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesStain0";
	rename -uid "7361D927-1D4A-E873-1CF2-99A9A7EA193A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesStain1";
	rename -uid "C8C10802-2E43-19A4-B52F-0290F74E4FAB";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSillCubesFibrousDamageDifference";
	rename -uid "0C067403-6148-D738-0184-11949BE2177D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesFibrousDamageDifference0";
	rename -uid "4E637F31-CF43-FF59-2127-92A47B58EB90";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesFibrousDamageDifference1";
	rename -uid "5A045DED-2546-1378-0BFF-B0915BDAB870";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSillCubesFibrousDamageAmount";
	rename -uid "CE5B1073-034C-96F9-B16A-4DA96EF914A2";
createNode plusMinusAverage -n "MaterialSillCubesFibrousDamage";
	rename -uid "FB4680D5-084D-3AEF-CD17-A997C91FB969";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesFibrousDamage0";
	rename -uid "A2925645-D14A-EA34-62F5-21B86B115682";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesFibrousDamage1";
	rename -uid "56D38D6E-8C42-FF83-AE21-C38A8FC8DDB6";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSillCubesLossOfFinishDifference";
	rename -uid "AC05A111-5648-82FA-2260-4590F8DE0895";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesLossOfFinishDifference0";
	rename -uid "651E2831-3F49-FACF-B1A3-4BB4BD031BAB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesLossOfFinishDifference1";
	rename -uid "30C35CC6-A346-3953-7BE7-F9B938DF0737";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSillCubesLossOfFinishAmount";
	rename -uid "49466AE0-7849-8E3C-1520-628C9A4BA35F";
createNode plusMinusAverage -n "MaterialSillCubesLossOfFinish";
	rename -uid "CA1E3415-9C42-41BB-23AB-39A1A91FBB19";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSillCubesLossOfFinish0";
	rename -uid "AEBBEA8A-A644-FB8A-2744-18B349F58006";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSillCubesLossOfFinish1";
	rename -uid "4BB9AF90-1644-2256-485F-32B62C47D18C";
	setAttr ".i2" 1;
createNode clamp -n "MaterialSillCubesColourInputLimit";
	rename -uid "D5DBD4FD-644A-1EB0-B2C3-BD90223765E9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSillCubesReliefInputLimit";
	rename -uid "59981D8F-F046-7751-AD6E-6A971B9F5A65";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSillCubesFinishInputLimit";
	rename -uid "E1B1E230-1D43-0AA2-2674-C1A96E4290D3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSillCubesBody";
	rename -uid "49CAEE4D-164D-684F-53C6-818C03622F45";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.0074990322 0.0043914421 0.0027317428 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.039546236 0.014443844 0.0056053917 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.15592647 0.05780543 0.024157632 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.49693298 0.25415209 0.088655584 ;
createNode ramp -n "MaterialSillCubesFinish";
	rename -uid "678D5D2E-BD42-48A2-50EF-A38E9E158208";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.73900002 0.73900002 0.73900002 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialSillCubesFieldSection";
	rename -uid "E6DF8995-0D40-16A0-EEF8-1CA0B7FBB229";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSillCubes";
	rename -uid "58FD864B-CD41-1AE1-E432-6C95E3154BB0";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.67999999999999994 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 45 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 6.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.22 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.468000054359436;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".subsurface" 0.05000000074505806;
	setAttr ".subsurface_scale" 0.022600000000000002;
	setAttr ".coat" 0.008999999612569809;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [16.7, 19.8, 0.6799999999999999], \"componentUuid\": \"1b6736db-2ddc-51de-b9eb-b28487244298\", \"composition\": \"Deal, crumbs and raised grain\", \"depthCm\": 0.6799999999999999, \"digest\": \"dc3845a0af94f6997c28afdb15843e5c3aab1677631dfae49bcb8953b1f45b29\", \"domain\": \"surfaceHeight\", \"evidence\": \"Friable brown heart and angular breaks at the damp joint. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"Brown timber loss\", \"fineMm\": 0.22, \"finish\": \"Low soft pits between brittle cubes\", \"heightCm\": 19.8, \"high\": 0.928, \"ior\": 1.468, \"key\": \"SillCubes\", \"largeMm\": 45, \"layerUuid\": \"0e54a163-3cc5-50c5-81b8-e9085304f957\", \"liquid\": false, \"low\": 0.55, \"midMm\": 6.5, \"name\": \"Crumbled deal sill\", \"objectUuid\": \"1ced6131-2122-598a-8b43-6c558cb1892f\", \"offset\": 0.076, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Long neglected masonry pocket behind the sill\", \"placementRules\": {\"opposite\": null, \"phase\": \"now dry\", \"pores\": \"unresolved\", \"position\": [0.076, 0.473, 0.746, 0.693], \"profile\": {\"angle\": 2, \"count\": 8, \"cut\": 0.128, \"ends\": 11, \"warp\": 0.084}, \"seat\": \"4a817c93-0b21-5b58-8ae0-3a07757199b8\", \"side\": 1, \"support\": {\"asset\": \"DealBoards\", \"book\": \"Joiner\", \"digest\": \"94c4af050a9a604879ccdb3609378eb32a7ff7f4d5fb8e0982f9e49b931de3fd\", \"kind\": \"support\", \"uuid\": \"ed962d90-4c5b-54d6-adde-5f2fcc6596d7\"}}, \"process\": \"study_fungus_checks\", \"runs\": 8, \"settings\": {\"anisotropy\": 0.18, \"coat\": 0.009, \"subsurface\": 0.05, \"subsurfaceMm\": 0.226}, \"sources\": [\"https://www.engineshed.scot/building-advice/building-materials/timber/\", \"https://www.spab.org.uk/advice/timber-decaying-fungi\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Two intersecting sets of intermittent breaks\", \"tones\": [\"150e09\", \"382011\", \"6e442b\", \"bb8a54\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"b307dc3a-bf4f-5c2d-9f30-41e3386bc1ea\", \"warpFraction\": 0.084, \"widthCm\": 16.7}");
createNode bump2d -n "MaterialSillCubesImpression";
	rename -uid "CAF69539-064D-AEA7-6F34-57AA9F50F18F";
	setAttr ".bd" 0.68000000715255737;
createNode shadingEngine -n "MaterialSillCubesCasting";
	rename -uid "11A49984-924F-5035-27D9-5F8FB7B9B19B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "2298DB14-0443-73E0-94A3-DFBC75A60809";
createNode polyCube -n "polyCube1";
	rename -uid "FC3D0290-3841-D518-4509-4EACC53D64B7";
	setAttr ".w" 16.7;
	setAttr ".h" 3.674;
	setAttr ".d" 19.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel1";
	rename -uid "7FAA9181-8A4B-96A0-4B01-8AA2E4621AE0";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSillCubesRead";
	rename -uid "FC27C4FE-7144-902D-AC6D-A8A81A84CA88";
	setAttr ".i1" -type "float3" 0.58618277 0.73460579 1 ;
createNode ramp -n "MaterialLedgerFaultBreadth";
	rename -uid "D58362CA-CF43-E9D7-3AED-DD896B04B9C1";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialLedgerFaultBreadthFrame";
	rename -uid "F47B74FB-474A-A236-08D5-18A684FBE647";
createNode ramp -n "MaterialLedgerFaultLength";
	rename -uid "8A326340-CF4F-2184-6314-61BA3EF79866";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialLedgerFaultLengthFrame";
	rename -uid "5BBA36EF-7341-3B8A-FD50-569ADEABE913";
createNode noise -n "MaterialLedgerFaultColourCloud";
	rename -uid "7CAEE2A7-5C47-004E-CDB4-5CB25CE8E108";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLedgerFaultColourCloudMatrix";
	rename -uid "87C2163C-AA45-9D62-EA48-6095FABF3996";
	setAttr ".re" -type "float2" 2 3 ;
	setAttr ".of" -type "float2" 0.45960999 0.16308594 ;
createNode noise -n "MaterialLedgerFaultVelour";
	rename -uid "3343E365-6545-D5FA-3EEB-238C08828879";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerFaultVelourMatrix";
	rename -uid "E26A36FE-D748-F149-B935-63929FB5D1E7";
	setAttr ".re" -type "float2" 29 42 ;
	setAttr ".of" -type "float2" 0.10591125 0.16917419 ;
createNode noise -n "MaterialLedgerFaultFinalTooth";
	rename -uid "28DC7331-214E-F828-43D1-FFB2D9AAA334";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerFaultFinalToothMatrix";
	rename -uid "B7C3365F-3643-4831-7B07-13BD2493FBC7";
	setAttr ".re" -type "float2" 738 1295 ;
	setAttr ".of" -type "float2" 0.06149292 0.84846497 ;
createNode noise -n "MaterialLedgerFaultWoodRuns";
	rename -uid "DE42E28D-5249-358E-3FE1-0599EF15AB86";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLedgerFaultWoodRunsMatrix";
	rename -uid "5032E857-A44E-7A94-798C-05A3D53664EA";
	setAttr ".re" -type "float2" 77 10 ;
	setAttr ".of" -type "float2" 0.40432739 0.65463257 ;
	setAttr ".r" -1;
createNode noise -n "MaterialLedgerFaultSkips";
	rename -uid "52F2719D-4D4E-CF28-2FB9-4181C5ACC096";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialLedgerFaultSkipsMatrix";
	rename -uid "328255F8-2046-D3B4-AE59-6DB9BA0938B3";
	setAttr ".re" -type "float2" 142 13 ;
	setAttr ".of" -type "float2" 0.43330383 0.99569702 ;
	setAttr ".r" -1;
createNode noise -n "MaterialLedgerFaultKnotRotation";
	rename -uid "E5DFC27F-4D41-D3B3-18FA-B985F92C3D0A";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialLedgerFaultKnotRotationMatrix";
	rename -uid "1ECD1D21-B04D-7A0B-C9E0-FFBB8706746A";
	setAttr ".of" -type "float2" 0.50338745 0.68966675 ;
createNode plusMinusAverage -n "MaterialLedgerFaultVerticalWander";
	rename -uid "7DAA55E4-8540-17BD-349C-F68403804AF6";
	setAttr -s 4 ".i1[3]"  -0.02444;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerFaultVerticalWander0";
	rename -uid "C8DCD103-8747-FB78-4728-8CB213AE0303";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultVerticalWander1";
	rename -uid "D4D32C0E-DE40-BCB1-AF69-B086134CD82A";
	setAttr ".i2" 0.04324;
createNode multDL -n "MaterialLedgerFaultVerticalWander2";
	rename -uid "6BDFBE89-3040-2117-A2DB-7AB304B9F450";
	setAttr ".i2" 0.00564;
createNode plusMinusAverage -n "MaterialLedgerFaultCrossBreak";
	rename -uid "6E697A9E-FA4D-3BBA-A056-5C900341F375";
	setAttr -s 4 ".i1[3]"  -0.01598;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerFaultCrossBreak0";
	rename -uid "00635D7A-C043-C62A-E637-308720DF4A6C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultCrossBreak1";
	rename -uid "8DE68F5D-4047-F91B-32F9-A89DFDE76501";
	setAttr ".i2" 0.027729999999999998;
createNode multDL -n "MaterialLedgerFaultCrossBreak2";
	rename -uid "EE52CC3E-5040-C4F6-34E3-60B514A4E1D0";
	setAttr ".i2" 0.00423;
createNode clamp -n "MaterialLedgerFaultEarlywoodLimit";
	rename -uid "19F79DD2-ED4E-815A-DDEE-398F05B0166A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultEarlywood";
	rename -uid "035BE1A3-C34F-891C-0FB1-96A894A9D681";
	setAttr ".in" 2;
	setAttr -s 92 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.020677119493484497;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.028546970337629318;
	setAttr ".cel[2].ec" -type "float3" 0.6710735 0.6710735 0.6710735 ;
	setAttr ".cel[3].ep" 0.031510941684246063;
	setAttr ".cel[3].ec" -type "float3" 0.89476466 0.89476466 0.89476466 ;
	setAttr ".cel[4].ep" 0.034985940903425217;
	setAttr ".cel[4].ec" -type "float3" 0.57264942 0.57264942 0.57264942 ;
	setAttr ".cel[5].ep" 0.043469026684761047;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.079557232558727264;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.084977008402347565;
	setAttr ".cel[7].ec" -type "float3" 0.72083485 0.72083485 0.72083485 ;
	setAttr ".cel[8].ep" 0.087018221616744995;
	setAttr ".cel[8].ec" -type "float3" 0.9611131 0.9611131 0.9611131 ;
	setAttr ".cel[9].ep" 0.089411370456218719;
	setAttr ".cel[9].ec" -type "float3" 0.61511236 0.61511236 0.61511236 ;
	setAttr ".cel[10].ep" 0.095253467559814453;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.13200481235980988;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.14039613306522369;
	setAttr ".cel[12].ec" -type "float3" 0.5259552 0.5259552 0.5259552 ;
	setAttr ".cel[13].ep" 0.14355650544166565;
	setAttr ".cel[13].ec" -type "float3" 0.70127356 0.70127356 0.70127356 ;
	setAttr ".cel[14].ep" 0.14726175367832184;
	setAttr ".cel[14].ec" -type "float3" 0.44881508 0.44881508 0.44881508 ;
	setAttr ".cel[15].ep" 0.15630695223808289;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.18549063801765442;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.193604975938797;
	setAttr ".cel[17].ec" -type "float3" 0.58855075 0.58855075 0.58855075 ;
	setAttr ".cel[18].ep" 0.19666104018688202;
	setAttr ".cel[18].ec" -type "float3" 0.78473437 0.78473437 0.78473437 ;
	setAttr ".cel[19].ep" 0.2002439945936203;
	setAttr ".cel[19].ec" -type "float3" 0.50222999 0.50222999 0.50222999 ;
	setAttr ".cel[20].ep" 0.20899063348770142;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.23898689448833466;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.24670049548149109;
	setAttr ".cel[22].ec" -type "float3" 0.52279997 0.52279997 0.52279997 ;
	setAttr ".cel[23].ep" 0.24960562586784363;
	setAttr ".cel[23].ec" -type "float3" 0.69706661 0.69706661 0.69706661 ;
	setAttr ".cel[24].ep" 0.25301161408424377;
	setAttr ".cel[24].ec" -type "float3" 0.44612265 0.44612265 0.44612265 ;
	setAttr ".cel[25].ep" 0.26132628321647644;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.29796186089515686;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.30407339334487915;
	setAttr ".cel[27].ec" -type "float3" 0.61396414 0.61396414 0.61396414 ;
	setAttr ".cel[28].ep" 0.30637514591217041;
	setAttr ".cel[28].ec" -type "float3" 0.81861889 0.81861889 0.81861889 ;
	setAttr ".cel[29].ep" 0.30907374620437622;
	setAttr ".cel[29].ec" -type "float3" 0.52391607 0.52391607 0.52391607 ;
	setAttr ".cel[30].ep" 0.31566151976585388;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.35778400301933289;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.36401551961898804;
	setAttr ".cel[32].ec" -type "float3" 0.57799679 0.57799679 0.57799679 ;
	setAttr ".cel[33].ep" 0.36636248230934143;
	setAttr ".cel[33].ec" -type "float3" 0.77066237 0.77066237 0.77066237 ;
	setAttr ".cel[34].ep" 0.36911407113075256;
	setAttr ".cel[34].ec" -type "float3" 0.49322394 0.49322394 0.49322394 ;
	setAttr ".cel[35].ep" 0.37583115696907043;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.41065603494644165;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.4158521294593811;
	setAttr ".cel[37].ec" -type "float3" 0.58322465 0.58322465 0.58322465 ;
	setAttr ".cel[38].ep" 0.41780909895896912;
	setAttr ".cel[38].ec" -type "float3" 0.77763289 0.77763289 0.77763289 ;
	setAttr ".cel[39].ep" 0.42010346055030823;
	setAttr ".cel[39].ec" -type "float3" 0.49768505 0.49768505 0.49768505 ;
	setAttr ".cel[40].ep" 0.42570441961288452;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.46120387315750122;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.46813753247261047;
	setAttr ".cel[42].ec" -type "float3" 0.61776757 0.61776757 0.61776757 ;
	setAttr ".cel[43].ep" 0.4707489013671875;
	setAttr ".cel[43].ec" -type "float3" 0.82369012 0.82369012 0.82369012 ;
	setAttr ".cel[44].ep" 0.47381049394607544;
	setAttr ".cel[44].ec" -type "float3" 0.52716166 0.52716166 0.52716166 ;
	setAttr ".cel[45].ep" 0.48128443956375122;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.52668303251266479;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.53237777948379517;
	setAttr ".cel[47].ec" -type "float3" 0.52831358 0.52831358 0.52831358 ;
	setAttr ".cel[48].ep" 0.53452253341674805;
	setAttr ".cel[48].ec" -type "float3" 0.70441806 0.70441806 0.70441806 ;
	setAttr ".cel[49].ep" 0.53703713417053223;
	setAttr ".cel[49].ec" -type "float3" 0.45082757 0.45082757 0.45082757 ;
	setAttr ".cel[50].ep" 0.54317563772201538;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.57407987117767334;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.57932686805725098;
	setAttr ".cel[52].ec" -type "float3" 0.70726228 0.70726228 0.70726228 ;
	setAttr ".cel[53].ep" 0.58130300045013428;
	setAttr ".cel[53].ec" -type "float3" 0.94301635 0.94301635 0.94301635 ;
	setAttr ".cel[54].ep" 0.58361983299255371;
	setAttr ".cel[54].ec" -type "float3" 0.60353047 0.60353047 0.60353047 ;
	setAttr ".cel[55].ep" 0.58927565813064575;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.62483066320419312;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.63026368618011475;
	setAttr ".cel[57].ec" -type "float3" 0.61020297 0.61020297 0.61020297 ;
	setAttr ".cel[58].ep" 0.63230985403060913;
	setAttr ".cel[58].ec" -type "float3" 0.813604 0.813604 0.813604 ;
	setAttr ".cel[59].ep" 0.63470888137817383;
	setAttr ".cel[59].ec" -type "float3" 0.52070653 0.52070653 0.52070653 ;
	setAttr ".cel[60].ep" 0.64056521654129028;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.69609665870666504;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.70184916257858276;
	setAttr ".cel[62].ec" -type "float3" 0.70268482 0.70268482 0.70268482 ;
	setAttr ".cel[63].ep" 0.70401573181152344;
	setAttr ".cel[63].ec" -type "float3" 0.93691307 0.93691307 0.93691307 ;
	setAttr ".cel[64].ep" 0.70655578374862671;
	setAttr ".cel[64].ec" -type "float3" 0.5996244 0.5996244 0.5996244 ;
	setAttr ".cel[65].ep" 0.71275657415390015;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.74538618326187134;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.75092172622680664;
	setAttr ".cel[67].ec" -type "float3" 0.57524669 0.57524669 0.57524669 ;
	setAttr ".cel[68].ep" 0.75300651788711548;
	setAttr ".cel[68].ec" -type "float3" 0.76699555 0.76699555 0.76699555 ;
	setAttr ".cel[69].ep" 0.7554507851600647;
	setAttr ".cel[69].ec" -type "float3" 0.49087715 0.49087715 0.49087715 ;
	setAttr ".cel[70].ep" 0.7614176869392395;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.79973787069320679;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.80826246738433838;
	setAttr ".cel[72].ec" -type "float3" 0.52539521 0.52539521 0.52539521 ;
	setAttr ".cel[73].ep" 0.81147301197052002;
	setAttr ".cel[73].ec" -type "float3" 0.70052695 0.70052695 0.70052695 ;
	setAttr ".cel[74].ep" 0.81523710489273071;
	setAttr ".cel[74].ec" -type "float3" 0.44833723 0.44833723 0.44833723 ;
	setAttr ".cel[75].ep" 0.82442599534988403;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.85708743333816528;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.86601555347442627;
	setAttr ".cel[77].ec" -type "float3" 0.61690354 0.61690354 0.61690354 ;
	setAttr ".cel[78].ep" 0.86937808990478516;
	setAttr ".cel[78].ec" -type "float3" 0.82253808 0.82253808 0.82253808 ;
	setAttr ".cel[79].ep" 0.87332034111022949;
	setAttr ".cel[79].ec" -type "float3" 0.52642441 0.52642441 0.52642441 ;
	setAttr ".cel[80].ep" 0.88294416666030884;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.898345947265625;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.9063190221786499;
	setAttr ".cel[82].ec" -type "float3" 0.71119928 0.71119928 0.71119928 ;
	setAttr ".cel[83].ep" 0.90932190418243408;
	setAttr ".cel[83].ec" -type "float3" 0.94826573 0.94826573 0.94826573 ;
	setAttr ".cel[84].ep" 0.91284245252609253;
	setAttr ".cel[84].ec" -type "float3" 0.60689008 0.60689008 0.60689008 ;
	setAttr ".cel[85].ep" 0.9214368462562561;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.96596890687942505;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.97343993186950684;
	setAttr ".cel[87].ec" -type "float3" 0.54327977 0.54327977 0.54327977 ;
	setAttr ".cel[88].ep" 0.9762536883354187;
	setAttr ".cel[88].ec" -type "float3" 0.72437304 0.72437304 0.72437304 ;
	setAttr ".cel[89].ep" 0.97955256700515747;
	setAttr ".cel[89].ec" -type "float3" 0.46359873 0.46359873 0.46359873 ;
	setAttr ".cel[90].ep" 0.98760569095611572;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 1;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialLedgerFaultSoftPatchX";
	rename -uid "7C01BDB7-F344-378C-668C-F8BDE8EC8996";
	setAttr -s 3 ".i1[2]"  -0.7954945;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultSoftPatchX0";
	rename -uid "ACCC8360-A842-D344-32E4-57B557263706";
	setAttr ".i2" 1.4945406504579839;
createNode multDL -n "MaterialLedgerFaultSoftPatchX1";
	rename -uid "83CE3FAE-2C42-3A5E-5396-DBB59B314199";
	setAttr ".i2" -0.02608730409160465;
createNode plusMinusAverage -n "MaterialLedgerFaultSoftPatchY";
	rename -uid "4A9EAFC6-794F-B89B-63E5-7B92B6AD3B05";
	setAttr -s 3 ".i1[2]"  -0.10731325;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultSoftPatchY0";
	rename -uid "49939FCF-3A45-73E3-CE8F-C5A58B62B402";
	setAttr ".i2" 0.036511310538250026;
createNode multDL -n "MaterialLedgerFaultSoftPatchY1";
	rename -uid "3FF8003B-F849-AFF0-6880-0BA184C4B19C";
	setAttr ".i2" 2.0917315798250864;
createNode multDL -n "MaterialLedgerFaultSoftPatchUU";
	rename -uid "2AE7BEBE-C14A-8EE0-8521-E284A3D6140A";
createNode multDL -n "MaterialLedgerFaultSoftPatchVV";
	rename -uid "2D31520C-014D-E5A9-DF30-60B506C8D0A9";
createNode plusMinusAverage -n "MaterialLedgerFaultSoftPatchRadius";
	rename -uid "8195C37A-904D-9E57-A914-118F61251C3D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultSoftPatchRadius0";
	rename -uid "3759DF85-C84D-6AF2-18B2-CEB148FA9CD6";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultSoftPatchRadius1";
	rename -uid "D237B41F-4442-CE10-6C9A-DD82DFC22897";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialLedgerFaultBoundary";
	rename -uid "A136E826-214C-CA3A-3C8A-B88F3B0E2C2A";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerFaultBoundary0";
	rename -uid "01933FA2-174E-956F-B40E-F183FDEB04DA";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialLedgerFaultBoundary1";
	rename -uid "CEBA8AE4-5E4C-9A36-A52C-CC815F4361B0";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialLedgerFaultBoundary2";
	rename -uid "D2AAC903-5142-7507-F89A-DE8C94FA62C1";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialLedgerFaultDisintegratedLimit";
	rename -uid "19425E02-514C-A4A1-F169-6E92BF4039B1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultDisintegrated";
	rename -uid "26B457D0-FA4F-2562-8758-2BB07FC0E150";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialLedgerFaultCarpentry";
	rename -uid "171E14A8-8C4C-CE81-B308-4A956404BAAD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLedgerFaultCarpentry0";
	rename -uid "4FCCD07F-414B-AB10-9120-1C92BC222B69";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialLedgerFaultCarpentry1";
	rename -uid "D864AD72-EC4B-513F-1AFD-468BAD762D9C";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialLedgerFaultCarpentry2";
	rename -uid "1A124C94-3048-54CC-BE13-6BB6315A8930";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialLedgerFaultCarpentry3";
	rename -uid "AA333845-4E4A-9B1C-BFF6-5BB16308F625";
	setAttr ".i2" 0.17;
createNode clamp -n "MaterialLedgerFaultLongFractureLimit";
	rename -uid "7AEA512C-6F4E-765A-81EF-638B717A2926";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultLongFracture";
	rename -uid "B1D1E94D-5141-7462-92C9-9DB35D0B20B4";
	setAttr ".in" 2;
	setAttr -s 47 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.059279061853885651;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.066477775573730469;
	setAttr ".cel[2].ec" -type "float3" 0.52921569 0.52921569 0.52921569 ;
	setAttr ".cel[3].ep" 0.069188974797725677;
	setAttr ".cel[3].ec" -type "float3" 0.70562094 0.70562094 0.70562094 ;
	setAttr ".cel[4].ep" 0.072367630898952484;
	setAttr ".cel[4].ec" -type "float3" 0.45159742 0.45159742 0.45159742 ;
	setAttr ".cel[5].ep" 0.080127276480197906;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.17096376419067383;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.17983624339103699;
	setAttr ".cel[7].ec" -type "float3" 0.57411212 0.57411212 0.57411212 ;
	setAttr ".cel[8].ep" 0.18317782878875732;
	setAttr ".cel[8].ec" -type "float3" 0.76548278 0.76548278 0.76548278 ;
	setAttr ".cel[9].ep" 0.18709553778171539;
	setAttr ".cel[9].ec" -type "float3" 0.48990899 0.48990899 0.48990899 ;
	setAttr ".cel[10].ep" 0.19665937125682831;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.24516579508781433;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.25555506348609924;
	setAttr ".cel[12].ec" -type "float3" 0.65463305 0.65463305 0.65463305 ;
	setAttr ".cel[13].ep" 0.25946789979934692;
	setAttr ".cel[13].ec" -type "float3" 0.87284404 0.87284404 0.87284404 ;
	setAttr ".cel[14].ep" 0.26405537128448486;
	setAttr ".cel[14].ec" -type "float3" 0.55862021 0.55862021 0.55862021 ;
	setAttr ".cel[15].ep" 0.27525418996810913;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.40147539973258972;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.40938228368759155;
	setAttr ".cel[17].ec" -type "float3" 0.70834112 0.70834112 0.70834112 ;
	setAttr ".cel[18].ep" 0.41236022114753723;
	setAttr ".cel[18].ec" -type "float3" 0.94445485 0.94445485 0.94445485 ;
	setAttr ".cel[19].ep" 0.41585156321525574;
	setAttr ".cel[19].ec" -type "float3" 0.60445112 0.60445112 0.60445112 ;
	setAttr ".cel[20].ep" 0.42437458038330078;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.4943263828754425;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.50566810369491577;
	setAttr ".cel[22].ec" -type "float3" 0.57368612 0.57368612 0.57368612 ;
	setAttr ".cel[23].ep" 0.50993967056274414;
	setAttr ".cel[23].ec" -type "float3" 0.76491481 0.76491481 0.76491481 ;
	setAttr ".cel[24].ep" 0.51494771242141724;
	setAttr ".cel[24].ec" -type "float3" 0.48954546 0.48954546 0.48954546 ;
	setAttr ".cel[25].ep" 0.52717316150665283;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.58645123243331909;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.59528976678848267;
	setAttr ".cel[27].ec" -type "float3" 0.59945422 0.59945422 0.59945422 ;
	setAttr ".cel[28].ep" 0.59861856698989868;
	setAttr ".cel[28].ec" -type "float3" 0.7992723 0.7992723 0.7992723 ;
	setAttr ".cel[29].ep" 0.60252124071121216;
	setAttr ".cel[29].ec" -type "float3" 0.51153427 0.51153427 0.51153427 ;
	setAttr ".cel[30].ep" 0.61204850673675537;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.71115571260452271;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.71854245662689209;
	setAttr ".cel[32].ec" -type "float3" 0.70788223 0.70788223 0.70788223 ;
	setAttr ".cel[33].ep" 0.72132450342178345;
	setAttr ".cel[33].ec" -type "float3" 0.94384295 0.94384295 0.94384295 ;
	setAttr ".cel[34].ep" 0.72458618879318237;
	setAttr ".cel[34].ec" -type "float3" 0.60405946 0.60405946 0.60405946 ;
	setAttr ".cel[35].ep" 0.73254853487014771;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.81598883867263794;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.82653886079788208;
	setAttr ".cel[37].ec" -type "float3" 0.5198859 0.5198859 0.5198859 ;
	setAttr ".cel[38].ep" 0.83051222562789917;
	setAttr ".cel[38].ec" -type "float3" 0.69318122 0.69318122 0.69318122 ;
	setAttr ".cel[39].ep" 0.8351706862449646;
	setAttr ".cel[39].ec" -type "float3" 0.44363597 0.44363597 0.44363597 ;
	setAttr ".cel[40].ep" 0.84654271602630615;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.9114493727684021;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.92124885320663452;
	setAttr ".cel[42].ec" -type "float3" 0.58943254 0.58943254 0.58943254 ;
	setAttr ".cel[43].ep" 0.92493951320648193;
	setAttr ".cel[43].ec" -type "float3" 0.78591007 0.78591007 0.78591007 ;
	setAttr ".cel[44].ep" 0.92926657199859619;
	setAttr ".cel[44].ec" -type "float3" 0.50298244 0.50298244 0.50298244 ;
	setAttr ".cel[45].ep" 0.93982964754104614;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 1;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialLedgerFaultShortFractureLimit";
	rename -uid "E93F65CE-6541-CE1E-F617-55849803B583";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultShortFracture";
	rename -uid "BA7E6EC9-BE43-15CA-265D-119A94B42B80";
	setAttr ".in" 2;
	setAttr -s 67 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.036386925727128983;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.040774263441562653;
	setAttr ".cel[2].ec" -type "float3" 0.67538363 0.67538363 0.67538363 ;
	setAttr ".cel[3].ep" 0.042426638305187225;
	setAttr ".cel[3].ec" -type "float3" 0.9005115 0.9005115 0.9005115 ;
	setAttr ".cel[4].ep" 0.044363901019096375;
	setAttr ".cel[4].ec" -type "float3" 0.57632738 0.57632738 0.57632738 ;
	setAttr ".cel[5].ep" 0.049093108624219894;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.11178912967443466;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.11647783219814301;
	setAttr ".cel[7].ec" -type "float3" 0.61040598 0.61040598 0.61040598 ;
	setAttr ".cel[8].ep" 0.11824370920658112;
	setAttr ".cel[8].ec" -type "float3" 0.81387466 0.81387466 0.81387466 ;
	setAttr ".cel[9].ep" 0.12031404674053192;
	setAttr ".cel[9].ec" -type "float3" 0.52087981 0.52087981 0.52087981 ;
	setAttr ".cel[10].ep" 0.12536810338497162;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.1890062540769577;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.19499592483043671;
	setAttr ".cel[12].ec" -type "float3" 0.66299194 0.66299194 0.66299194 ;
	setAttr ".cel[13].ep" 0.19725178182125092;
	setAttr ".cel[13].ec" -type "float3" 0.88398921 0.88398921 0.88398921 ;
	setAttr ".cel[14].ep" 0.19989657402038574;
	setAttr ".cel[14].ec" -type "float3" 0.5657531 0.5657531 0.5657531 ;
	setAttr ".cel[15].ep" 0.20635296404361725;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.25098839402198792;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.25535550713539124;
	setAttr ".cel[17].ec" -type "float3" 0.52561951 0.52561951 0.52561951 ;
	setAttr ".cel[18].ep" 0.25700026750564575;
	setAttr ".cel[18].ec" -type "float3" 0.70082599 0.70082599 0.70082599 ;
	setAttr ".cel[19].ep" 0.25892859697341919;
	setAttr ".cel[19].ec" -type "float3" 0.44852865 0.44852865 0.44852865 ;
	setAttr ".cel[20].ep" 0.26363599300384521;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.33928105235099792;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.34390377998352051;
	setAttr ".cel[22].ec" -type "float3" 0.62253916 0.62253916 0.62253916 ;
	setAttr ".cel[23].ep" 0.34564480185508728;
	setAttr ".cel[23].ec" -type "float3" 0.8300522 0.8300522 0.8300522 ;
	setAttr ".cel[24].ep" 0.34768602252006531;
	setAttr ".cel[24].ec" -type "float3" 0.53123337 0.53123337 0.53123337 ;
	setAttr ".cel[25].ep" 0.35266894102096558;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.41820639371871948;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.42383190989494324;
	setAttr ".cel[27].ec" -type "float3" 0.56050795 0.56050795 0.56050795 ;
	setAttr ".cel[28].ep" 0.42595061659812927;
	setAttr ".cel[28].ec" -type "float3" 0.7473439 0.7473439 0.7473439 ;
	setAttr ".cel[29].ep" 0.42843461036682129;
	setAttr ".cel[29].ec" -type "float3" 0.47830009 0.47830009 0.47830009 ;
	setAttr ".cel[30].ep" 0.43449845910072327;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.48045250773429871;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.48482242226600647;
	setAttr ".cel[32].ec" -type "float3" 0.5425306 0.5425306 0.5425306 ;
	setAttr ".cel[33].ep" 0.48646822571754456;
	setAttr ".cel[33].ec" -type "float3" 0.72337413 0.72337413 0.72337413 ;
	setAttr ".cel[34].ep" 0.48839780688285828;
	setAttr ".cel[34].ec" -type "float3" 0.46295944 0.46295944 0.46295944 ;
	setAttr ".cel[35].ep" 0.49310824275016785;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.56111091375350952;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.56561571359634399;
	setAttr ".cel[37].ec" -type "float3" 0.57141221 0.57141221 0.57141221 ;
	setAttr ".cel[38].ep" 0.56731230020523071;
	setAttr ".cel[38].ec" -type "float3" 0.7618829 0.7618829 0.7618829 ;
	setAttr ".cel[39].ep" 0.56930142641067505;
	setAttr ".cel[39].ec" -type "float3" 0.48760507 0.48760507 0.48760507 ;
	setAttr ".cel[40].ep" 0.57415717840194702;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.65764397382736206;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.66301769018173218;
	setAttr ".cel[42].ec" -type "float3" 0.6928283 0.6928283 0.6928283 ;
	setAttr ".cel[43].ep" 0.66504156589508057;
	setAttr ".cel[43].ec" -type "float3" 0.92377108 0.92377108 0.92377108 ;
	setAttr ".cel[44].ep" 0.66741436719894409;
	setAttr ".cel[44].ec" -type "float3" 0.59121352 0.59121352 0.59121352 ;
	setAttr ".cel[45].ep" 0.6732068657875061;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.72658944129943848;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.7331584095954895;
	setAttr ".cel[47].ec" -type "float3" 0.60241479 0.60241479 0.60241479 ;
	setAttr ".cel[48].ep" 0.73563241958618164;
	setAttr ".cel[48].ec" -type "float3" 0.80321968 0.80321968 0.80321968 ;
	setAttr ".cel[49].ep" 0.73853302001953125;
	setAttr ".cel[49].ec" -type "float3" 0.51406062 0.51406062 0.51406062 ;
	setAttr ".cel[50].ep" 0.74561381340026855;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.79412907361984253;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.80180895328521729;
	setAttr ".cel[52].ec" -type "float3" 0.69824684 0.69824684 0.69824684 ;
	setAttr ".cel[53].ep" 0.80470132827758789;
	setAttr ".cel[53].ec" -type "float3" 0.93099582 0.93099582 0.93099582 ;
	setAttr ".cel[54].ep" 0.80809247493743896;
	setAttr ".cel[54].ec" -type "float3" 0.5958373 0.5958373 0.5958373 ;
	setAttr ".cel[55].ep" 0.81637072563171387;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.86960667371749878;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.87504804134368896;
	setAttr ".cel[57].ec" -type "float3" 0.72052157 0.72052157 0.72052157 ;
	setAttr ".cel[58].ep" 0.87709742784500122;
	setAttr ".cel[58].ec" -type "float3" 0.96069545 0.96069545 0.96069545 ;
	setAttr ".cel[59].ep" 0.87950009107589722;
	setAttr ".cel[59].ec" -type "float3" 0.6148451 0.6148451 0.6148451 ;
	setAttr ".cel[60].ep" 0.88536548614501953;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.96661233901977539;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.97307825088500977;
	setAttr ".cel[62].ec" -type "float3" 0.55831987 0.55831987 0.55831987 ;
	setAttr ".cel[63].ep" 0.97551345825195312;
	setAttr ".cel[63].ec" -type "float3" 0.74442643 0.74442643 0.74442643 ;
	setAttr ".cel[64].ep" 0.97836852073669434;
	setAttr ".cel[64].ec" -type "float3" 0.47643292 0.47643292 0.47643292 ;
	setAttr ".cel[65].ep" 0.98533821105957031;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 1;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialLedgerFaultArrestedLimit";
	rename -uid "D382A3E3-EC44-795E-D415-6890D5B03A76";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultArrested";
	rename -uid "653C50D0-074C-2290-5B07-0EBF9C00ABFD";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.46000000834465027;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialLedgerFaultBrittle";
	rename -uid "80F572E1-DB45-740B-A7FB-24AC75F96649";
createNode max -n "MaterialLedgerFaultBrittleLines";
	rename -uid "7C18F3B3-D440-61EF-D46E-C297AD7D63BC";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode clamp -n "MaterialLedgerFaultLipsLimit";
	rename -uid "6FAF3E61-5C49-AE05-C06D-938DA87177ED";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultLips";
	rename -uid "4A4E53E0-FB41-3CC5-EB3E-22B025EE5289";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.16699999570846558;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[3].ep" 0.56999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialLedgerFaultCore";
	rename -uid "00284A64-7048-2A03-5EC3-0084DFA0D4A9";
	setAttr -s 5 ".i1[4]"  0.17;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLedgerFaultCore0";
	rename -uid "65491E04-614D-63D9-4184-6A8C54A821D1";
	setAttr ".i2" 0.54;
createNode multDL -n "MaterialLedgerFaultCore1";
	rename -uid "1E6A3356-FE46-FC30-7358-579983827A1D";
	setAttr ".i2" -0.5;
createNode multDL -n "MaterialLedgerFaultCore2";
	rename -uid "AA5FCAB5-9A4D-5D10-1BBF-B1A8C60B8B82";
	setAttr ".i2" 0.117;
createNode multDL -n "MaterialLedgerFaultCore3";
	rename -uid "0A43E1B7-E741-57AD-8024-FF8C60F25EDC";
	setAttr ".i2" 0.084;
createNode plusMinusAverage -n "MaterialLedgerFaultUnseated";
	rename -uid "E14F242C-7841-C513-D12F-F0B390F17BB0";
	setAttr -s 5 ".i1[4]"  0.51999998;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialLedgerFaultUnseated0";
	rename -uid "D186C383-B345-641E-68F3-04B1BCCC5CEA";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialLedgerFaultUnseated1";
	rename -uid "30C666BE-C14F-6184-2E56-B8BB307E0EAD";
	setAttr ".i2" -0.59;
createNode multDL -n "MaterialLedgerFaultUnseated2";
	rename -uid "60A5A593-4B45-125E-AFCC-7A8FADE6BA2A";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialLedgerFaultUnseated3";
	rename -uid "E2256722-D545-79E8-02A6-E0BA69053C0C";
	setAttr ".i2" 0.061;
createNode plusMinusAverage -n "MaterialLedgerFaultPoles";
	rename -uid "BA08B333-6841-213F-3F67-6FA7C42A2403";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialLedgerFaultPoles0";
	rename -uid "23381122-0C45-E3D3-A74E-0795B30589D4";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialLedgerFaultPoles1";
	rename -uid "A7EAD0B4-4E47-D1B5-E947-5CAC552AD268";
	setAttr ".i2" 0.16;
createNode multDL -n "MaterialLedgerFaultPoles2";
	rename -uid "C07ADC13-4041-9C31-3443-AF8237D7EB56";
	setAttr ".i2" 0.43;
createNode plusMinusAverage -n "MaterialLedgerFaultOldBoard";
	rename -uid "90F8E4EB-AA4B-F98E-FB42-77A4FE5D138F";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialLedgerFaultOldBoard0";
	rename -uid "DE3C1F4F-124E-0144-692A-03B6F85CEED0";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialLedgerFaultFibres";
	rename -uid "8F10575A-2043-B297-7308-A79640FB0564";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultFibres0";
	rename -uid "E23D6440-0547-2D84-2723-A0939AA3C9F1";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialLedgerFaultFibres1";
	rename -uid "63A8994B-324D-39B1-F8A5-488386048B8B";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialLedgerFaultStainDifference";
	rename -uid "4B27E635-9B47-6A4E-5EBA-BF9DBDB6FBD5";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultStainDifference0";
	rename -uid "CF5392B5-5541-EC15-4737-32B58342FD5C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultStainDifference1";
	rename -uid "8F2E8481-464D-BBF8-96A8-2D9C7D1B5A9E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialLedgerFaultStainAmount";
	rename -uid "2658C800-5F4F-8DBC-8C8F-8BA245196F43";
createNode plusMinusAverage -n "MaterialLedgerFaultStain";
	rename -uid "E7AE8655-3942-F9D5-EE73-2FB7FD656802";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultStain0";
	rename -uid "49AA99A9-9143-5A50-133B-EFB518FE898F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultStain1";
	rename -uid "3F2ADE93-5247-FE3A-04FA-2AA769E8F717";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialLedgerFaultFibrousDamageDifference";
	rename -uid "7130E31E-7249-56F0-F7E1-0D84448DAB31";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultFibrousDamageDifference0";
	rename -uid "F52044CE-E748-3E74-7E20-A9BB335BB81C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultFibrousDamageDifference1";
	rename -uid "1313B34B-0743-EFB0-31EA-A8B7E6B86670";
	setAttr ".i2" -1;
createNode multDL -n "MaterialLedgerFaultFibrousDamageAmount";
	rename -uid "38E7F64F-134B-ADC7-E982-389EDD15B215";
createNode plusMinusAverage -n "MaterialLedgerFaultFibrousDamage";
	rename -uid "B62D82C6-184A-11FB-5AAD-CCB1D5240837";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultFibrousDamage0";
	rename -uid "29058EA6-534B-417E-7AD5-458D62DE8C53";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultFibrousDamage1";
	rename -uid "45439138-1E4F-A428-6188-658CA88D4039";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialLedgerFaultLossOfFinishDifference";
	rename -uid "BBAF57A2-C54D-2A7A-1F45-A0BA3223907A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultLossOfFinishDifference0";
	rename -uid "FDD9D8B3-3E46-A218-F8A4-649163B78544";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultLossOfFinishDifference1";
	rename -uid "B31A2EC2-1546-452D-2251-4FAEEE3B9C1E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialLedgerFaultLossOfFinishAmount";
	rename -uid "859DCD03-D04E-B018-5AB2-0198A50DE296";
createNode plusMinusAverage -n "MaterialLedgerFaultLossOfFinish";
	rename -uid "89498821-C140-A4F0-2708-A091EDCA04E6";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialLedgerFaultLossOfFinish0";
	rename -uid "C6F3D184-234B-503E-5537-E980D6C80961";
	setAttr ".i2" 1;
createNode multDL -n "MaterialLedgerFaultLossOfFinish1";
	rename -uid "A923C908-D844-57D4-5604-F1813B3B6FA3";
	setAttr ".i2" 1;
createNode clamp -n "MaterialLedgerFaultColourInputLimit";
	rename -uid "D2D0C578-0144-D250-7F75-A39423965399";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialLedgerFaultReliefInputLimit";
	rename -uid "E57C0D70-C54D-9AAB-F369-1987F7E6AC46";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialLedgerFaultFinishInputLimit";
	rename -uid "717BD081-B54A-3070-3102-C295903FD540";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialLedgerFaultBody";
	rename -uid "EE5BFBBB-9641-A610-D6C8-8285C942BB6C";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.0080231931 0.0043914421 0.0033465358 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.027320892 0.010329823 0.006048833 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.17788842 0.061246052 0.022173885 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.55201143 0.27467731 0.097587347 ;
createNode ramp -n "MaterialLedgerFaultFinish";
	rename -uid "0DD59AEE-A741-334F-7F2D-1ABB6D1B3AD6";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.92799997 0.92799997 0.92799997 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.73900002 0.73900002 0.73900002 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
createNode ramp -n "MaterialLedgerFaultFieldSection";
	rename -uid "39E7DC47-5D4F-FFA9-3791-B6875F0C22A9";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialLedgerFault";
	rename -uid "B310623B-A54E-5624-5C10-DE8A20EDEE33";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 23.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.518 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 64.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 4.01 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.16 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.468000054359436;
	setAttr ".specular_anisotropy" 0.18000000715255737;
	setAttr ".subsurface" 0.05000000074505806;
	setAttr ".subsurface_scale" 0.022600000000000002;
	setAttr ".coat" 0.008999999612569809;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [11.8, 23.2, 0.518], \"componentUuid\": \"f1dd0e7a-b0a2-50c9-bef5-8e2754de0b91\", \"composition\": \"Conifer growth bands and exposed broken fibres\", \"depthCm\": 0.518, \"digest\": \"4efc28ab0c4be4727aed5659ede099c4a467f47d8bc7f25455ac8e078673b1ae\", \"domain\": \"surfaceHeight\", \"evidence\": \"Crumbs held between the remaining fibres of a beam. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"Brown timber loss\", \"fineMm\": 0.16, \"finish\": \"Loose cinnamon grain between hard ribs\", \"heightCm\": 23.2, \"high\": 0.928, \"ior\": 1.468, \"key\": \"LedgerFault\", \"largeMm\": 64.2, \"layerUuid\": \"722761af-10d9-5f5a-aa9d-86f483422541\", \"liquid\": false, \"low\": 0.55, \"midMm\": 4.01, \"name\": \"Joist end, dry broken grain\", \"objectUuid\": \"8837ea2e-78a9-5dc2-9736-ab18519c8932\", \"offset\": 0.533, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"In the joist end at wet stone courses, under the floor\", \"placementRules\": {\"opposite\": null, \"phase\": \"sheltered\", \"pores\": \"unresolved\", \"position\": [0.533, 0.042, 0.669, 0.478], \"profile\": {\"angle\": -1, \"count\": 9, \"cut\": 0.12, \"ends\": 13, \"warp\": 0.047}, \"seat\": \"5aae7eea-3965-56ae-833c-baddc41092c6\", \"side\": 1, \"support\": {\"asset\": \"PitchPine\", \"book\": \"Courses\", \"digest\": \"b5ad613303afe66f58968c7f94632ba781b71e21cb80c27ad3ecca40d969699b\", \"kind\": \"support\", \"uuid\": \"c0d7db0b-0297-5e41-9e67-ca16881af9f0\"}}, \"process\": \"study_fungus_checks\", \"runs\": 9, \"settings\": {\"anisotropy\": 0.18, \"coat\": 0.009, \"subsurface\": 0.05, \"subsurfaceMm\": 0.226}, \"sources\": [\"https://www.engineshed.scot/building-advice/building-materials/timber/\", \"https://www.spab.org.uk/advice/timber-decaying-fungi\"], \"structure\": \"Deep short cross cracks at the embedded end\", \"tones\": [\"160e0b\", \"2e1a12\", \"754629\", \"c48f58\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"149feadb-5f3a-5e80-9138-49f3a0f558b4\", \"warpFraction\": 0.047, \"widthCm\": 11.8}");
createNode bump2d -n "MaterialLedgerFaultImpression";
	rename -uid "9367CFAD-8446-F695-120A-6A86E88287E1";
	setAttr ".bd" 0.51800000667572021;
createNode shadingEngine -n "MaterialLedgerFaultCasting";
	rename -uid "97864610-AE45-19DA-20E2-7384071D70A1";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "152626BA-534D-76A3-C0C3-5480A4C1824D";
createNode polyCube -n "polyCube2";
	rename -uid "AD1DFEAF-B64D-1A84-835C-8EA16C3A1B22";
	setAttr ".w" 11.8;
	setAttr ".h" 2.596;
	setAttr ".d" 23.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel2";
	rename -uid "2D6ADE94-9C40-A459-0B67-8AAC767DD1D1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialLedgerFaultRead";
	rename -uid "2C747E2F-C64E-D4E4-6FEA-6191BBD88CC9";
	setAttr ".i1" -type "float3" 0.55098921 0.73843932 1 ;
createNode ramp -n "MaterialCellarRiserBreadth";
	rename -uid "B0C4966A-BF40-B4A9-DB3B-4F93B69E2124";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCellarRiserBreadthFrame";
	rename -uid "5D656F5B-0140-EAB0-484B-3D971A515275";
createNode ramp -n "MaterialCellarRiserLength";
	rename -uid "BD034DA1-2F46-FDA8-D28E-E19194BE68C9";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCellarRiserLengthFrame";
	rename -uid "9D8B1FA7-004F-0546-A6EF-B69174E4EA12";
createNode noise -n "MaterialCellarRiserColourCloud";
	rename -uid "49974743-3F4B-6CA0-899C-05A6662F5D49";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCellarRiserColourCloudMatrix";
	rename -uid "0FD7DAFE-084C-9457-81E7-91A4FA87AB98";
	setAttr ".re" -type "float2" 2 3 ;
	setAttr ".of" -type "float2" 0.67701721 0.64128113 ;
createNode noise -n "MaterialCellarRiserVelour";
	rename -uid "61E65507-0743-22B7-CCB9-348898DCC5D5";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCellarRiserVelourMatrix";
	rename -uid "0E1043AB-4F45-E01E-6239-1299DAB9D202";
	setAttr ".re" -type "float2" 38 55 ;
	setAttr ".of" -type "float2" 0.082305908 0.68640137 ;
createNode noise -n "MaterialCellarRiserFinalTooth";
	rename -uid "B3C12F01-5C4E-270D-B4AA-01990C962410";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 9;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCellarRiserFinalToothMatrix";
	rename -uid "1F382EBC-2B43-7D2D-4374-6CA1C5C18028";
	setAttr ".re" -type "float2" 55 96 ;
	setAttr ".of" -type "float2" 0.010269165 0.22998047 ;
createNode noise -n "MaterialCellarRiserWoodRuns";
	rename -uid "1D566A34-C041-7550-D6DC-E38A97413D66";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCellarRiserWoodRunsMatrix";
	rename -uid "D69C4544-8A4F-7716-F6F0-2E8E38ACF722";
	setAttr ".re" -type "float2" 101 13 ;
	setAttr ".of" -type "float2" 0.82319641 0.78012085 ;
	setAttr ".r" 4;
createNode noise -n "MaterialCellarRiserSkips";
	rename -uid "D26EFF0A-304E-20E8-B0D4-3A8F7B2B9BB0";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCellarRiserSkipsMatrix";
	rename -uid "ACF3AFA5-9D4D-3ADB-35A8-579569C29A7A";
	setAttr ".re" -type "float2" 190 17 ;
	setAttr ".of" -type "float2" 0.74996948 0.71742249 ;
	setAttr ".r" 4;
createNode noise -n "MaterialCellarRiserKnotRotation";
	rename -uid "87C04B21-194A-7091-4DD3-C3AA29BF92E1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCellarRiserKnotRotationMatrix";
	rename -uid "A5EE3C41-D44A-AB09-9506-148CD8295018";
	setAttr ".of" -type "float2" 0.067016602 0.013259888 ;
createNode plusMinusAverage -n "MaterialCellarRiserVerticalWander";
	rename -uid "E5E3A4EB-694A-A765-2278-C1AF1EC57683";
	setAttr -s 4 ".i1[3]"  -0.056680001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCellarRiserVerticalWander0";
	rename -uid "362C57D3-8043-433C-6BF9-769980BADD6F";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserVerticalWander1";
	rename -uid "FDCE4850-CE42-5C45-ABBA-F4A460B9727B";
	setAttr ".i2" 0.10028000000000001;
createNode multDL -n "MaterialCellarRiserVerticalWander2";
	rename -uid "938D1E28-0B44-A0BB-E6F1-E1BD5BD5427C";
	setAttr ".i2" 0.01308;
createNode plusMinusAverage -n "MaterialCellarRiserCrossBreak";
	rename -uid "057C5F89-CF48-ABD2-A051-6788FB50CCE8";
	setAttr -s 4 ".i1[3]"  -0.03706;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCellarRiserCrossBreak0";
	rename -uid "6A043BF5-134B-ED01-2036-C78A8BFC360B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserCrossBreak1";
	rename -uid "66261A14-CB4F-65B8-0290-489589AB4546";
	setAttr ".i2" 0.064309999999999992;
createNode multDL -n "MaterialCellarRiserCrossBreak2";
	rename -uid "E0D2C789-934B-7353-E69D-1C8C3F58AD27";
	setAttr ".i2" 0.00981;
createNode clamp -n "MaterialCellarRiserEarlywoodLimit";
	rename -uid "FF334820-B347-7FB1-3050-9DAC7FD3B3F8";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserEarlywood";
	rename -uid "BDFDE772-C54E-2809-C402-BE8A2F186D0E";
	setAttr ".in" 2;
	setAttr -s 112 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.009006178006529808;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.015520389191806316;
	setAttr ".cel[2].ec" -type "float3" 0.5894866 0.5894866 0.5894866 ;
	setAttr ".cel[3].ep" 0.017973793670535088;
	setAttr ".cel[3].ec" -type "float3" 0.78598213 0.78598213 0.78598213 ;
	setAttr ".cel[4].ep" 0.020850198343396187;
	setAttr ".cel[4].ec" -type "float3" 0.50302857 0.50302857 0.50302857 ;
	setAttr ".cel[5].ep" 0.027872011065483093;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.066405497491359711;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.07236965000629425;
	setAttr ".cel[7].ec" -type "float3" 0.59106869 0.59106869 0.59106869 ;
	setAttr ".cel[8].ep" 0.074615888297557831;
	setAttr ".cel[8].ec" -type "float3" 0.7880916 0.7880916 0.7880916 ;
	setAttr ".cel[9].ep" 0.077249407768249512;
	setAttr ".cel[9].ec" -type "float3" 0.50437862 0.50437862 0.50437862 ;
	setAttr ".cel[10].ep" 0.083678297698497772;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.1136924996972084;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.11891452968120575;
	setAttr ".cel[12].ec" -type "float3" 0.65155387 0.65155387 0.65155387 ;
	setAttr ".cel[13].ep" 0.12088126689195633;
	setAttr ".cel[13].ec" -type "float3" 0.86873847 0.86873847 0.86873847 ;
	setAttr ".cel[14].ep" 0.12318709492683411;
	setAttr ".cel[14].ec" -type "float3" 0.55599266 0.55599266 0.55599266 ;
	setAttr ".cel[15].ep" 0.12881603837013245;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.14895395934581757;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.15361066162586212;
	setAttr ".cel[17].ec" -type "float3" 0.72349614 0.72349614 0.72349614 ;
	setAttr ".cel[18].ep" 0.15536448359489441;
	setAttr ".cel[18].ec" -type "float3" 0.96466148 0.96466148 0.96466148 ;
	setAttr ".cel[19].ep" 0.15742069482803345;
	setAttr ".cel[19].ec" -type "float3" 0.61738336 0.61738336 0.61738336 ;
	setAttr ".cel[20].ep" 0.16244025528430939;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.19226455688476562;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.19937442243099213;
	setAttr ".cel[22].ec" -type "float3" 0.60882187 0.60882187 0.60882187 ;
	setAttr ".cel[23].ep" 0.20205217599868774;
	setAttr ".cel[23].ec" -type "float3" 0.81176251 0.81176251 0.81176251 ;
	setAttr ".cel[24].ep" 0.20519159734249115;
	setAttr ".cel[24].ec" -type "float3" 0.51952797 0.51952797 0.51952797 ;
	setAttr ".cel[25].ep" 0.21285548806190491;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.25152921676635742;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.25592508912086487;
	setAttr ".cel[27].ec" -type "float3" 0.58042377 0.58042377 0.58042377 ;
	setAttr ".cel[28].ep" 0.25758069753646851;
	setAttr ".cel[28].ec" -type "float3" 0.77389836 0.77389836 0.77389836 ;
	setAttr ".cel[29].ep" 0.2595217227935791;
	setAttr ".cel[29].ec" -type "float3" 0.49529496 0.49529496 0.49529496 ;
	setAttr ".cel[30].ep" 0.26426014304161072;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.29002925753593445;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.29564347863197327;
	setAttr ".cel[32].ec" -type "float3" 0.65719879 0.65719879 0.65719879 ;
	setAttr ".cel[33].ep" 0.29775795340538025;
	setAttr ".cel[33].ec" -type "float3" 0.87626499 0.87626499 0.87626499 ;
	setAttr ".cel[34].ep" 0.30023694038391113;
	setAttr ".cel[34].ec" -type "float3" 0.56080961 0.56080961 0.56080961 ;
	setAttr ".cel[35].ep" 0.30628865957260132;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.34009146690368652;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.34481272101402283;
	setAttr ".cel[37].ec" -type "float3" 0.63176066 0.63176066 0.63176066 ;
	setAttr ".cel[38].ep" 0.34659084677696228;
	setAttr ".cel[38].ec" -type "float3" 0.84234756 0.84234756 0.84234756 ;
	setAttr ".cel[39].ep" 0.34867557883262634;
	setAttr ".cel[39].ec" -type "float3" 0.53910244 0.53910244 0.53910244 ;
	setAttr ".cel[40].ep" 0.35376471281051636;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.37765702605247498;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.383135586977005;
	setAttr ".cel[42].ec" -type "float3" 0.61829752 0.61829752 0.61829752 ;
	setAttr ".cel[43].ep" 0.38519895076751709;
	setAttr ".cel[43].ec" -type "float3" 0.82439667 0.82439667 0.82439667 ;
	setAttr ".cel[44].ep" 0.38761806488037109;
	setAttr ".cel[44].ec" -type "float3" 0.52761388 0.52761388 0.52761388 ;
	setAttr ".cel[45].ep" 0.39352354407310486;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.42073625326156616;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.426850825548172;
	setAttr ".cel[47].ec" -type "float3" 0.60693169 0.60693169 0.60693169 ;
	setAttr ".cel[48].ep" 0.42915374040603638;
	setAttr ".cel[48].ec" -type "float3" 0.80924225 0.80924225 0.80924225 ;
	setAttr ".cel[49].ep" 0.43185368180274963;
	setAttr ".cel[49].ec" -type "float3" 0.51791507 0.51791507 0.51791507 ;
	setAttr ".cel[50].ep" 0.43844473361968994;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.47011777758598328;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.47535249590873718;
	setAttr ".cel[52].ec" -type "float3" 0.57603264 0.57603264 0.57603264 ;
	setAttr ".cel[53].ep" 0.47732400894165039;
	setAttr ".cel[53].ec" -type "float3" 0.76804352 0.76804352 0.76804352 ;
	setAttr ".cel[54].ep" 0.47963544726371765;
	setAttr ".cel[54].ec" -type "float3" 0.49154785 0.49154785 0.49154785 ;
	setAttr ".cel[55].ep" 0.48527806997299194;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.50870674848556519;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.51475065946578979;
	setAttr ".cel[57].ec" -type "float3" 0.62957811 0.62957811 0.62957811 ;
	setAttr ".cel[58].ep" 0.51702690124511719;
	setAttr ".cel[58].ec" -type "float3" 0.83943748 0.83943748 0.83943748 ;
	setAttr ".cel[59].ep" 0.51969563961029053;
	setAttr ".cel[59].ec" -type "float3" 0.53724003 0.53724003 0.53724003 ;
	setAttr ".cel[60].ep" 0.5262104868888855;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.56532162427902222;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.5702207088470459;
	setAttr ".cel[62].ec" -type "float3" 0.63158828 0.63158828 0.63158828 ;
	setAttr ".cel[63].ep" 0.57206583023071289;
	setAttr ".cel[63].ec" -type "float3" 0.84211773 0.84211773 0.84211773 ;
	setAttr ".cel[64].ep" 0.57422912120819092;
	setAttr ".cel[64].ec" -type "float3" 0.53895533 0.53895533 0.53895533 ;
	setAttr ".cel[65].ep" 0.57950997352600098;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.60505259037017822;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.61201155185699463;
	setAttr ".cel[67].ec" -type "float3" 0.52022928 0.52022928 0.52022928 ;
	setAttr ".cel[68].ep" 0.61463248729705811;
	setAttr ".cel[68].ec" -type "float3" 0.69363904 0.69363904 0.69363904 ;
	setAttr ".cel[69].ep" 0.61770528554916382;
	setAttr ".cel[69].ec" -type "float3" 0.44392899 0.44392899 0.44392899 ;
	setAttr ".cel[70].ep" 0.62520653009414673;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.64592850208282471;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.65039741992950439;
	setAttr ".cel[72].ec" -type "float3" 0.59958047 0.59958047 0.59958047 ;
	setAttr ".cel[73].ep" 0.65208053588867188;
	setAttr ".cel[73].ec" -type "float3" 0.79944062 0.79944062 0.79944062 ;
	setAttr ".cel[74].ep" 0.65405380725860596;
	setAttr ".cel[74].ec" -type "float3" 0.51164198 0.51164198 0.51164198 ;
	setAttr ".cel[75].ep" 0.65887093544006348;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.69190037250518799;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.69740569591522217;
	setAttr ".cel[77].ec" -type "float3" 0.55649066 0.55649066 0.55649066 ;
	setAttr ".cel[78].ep" 0.69947916269302368;
	setAttr ".cel[78].ec" -type "float3" 0.74198753 0.74198753 0.74198753 ;
	setAttr ".cel[79].ep" 0.70191007852554321;
	setAttr ".cel[79].ec" -type "float3" 0.47487202 0.47487202 0.47487202 ;
	setAttr ".cel[80].ep" 0.70784437656402588;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.74292969703674316;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.74979203939437866;
	setAttr ".cel[82].ec" -type "float3" 0.64130151 0.64130151 0.64130151 ;
	setAttr ".cel[83].ep" 0.7523764967918396;
	setAttr ".cel[83].ec" -type "float3" 0.85506868 0.85506868 0.85506868 ;
	setAttr ".cel[84].ep" 0.75540661811828613;
	setAttr ".cel[84].ec" -type "float3" 0.54724395 0.54724395 0.54724395 ;
	setAttr ".cel[85].ep" 0.76280367374420166;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.78992515802383423;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.7948833703994751;
	setAttr ".cel[87].ec" -type "float3" 0.66354907 0.66354907 0.66354907 ;
	setAttr ".cel[88].ep" 0.79675078392028809;
	setAttr ".cel[88].ec" -type "float3" 0.88473207 0.88473207 0.88473207 ;
	setAttr ".cel[89].ep" 0.79894012212753296;
	setAttr ".cel[89].ec" -type "float3" 0.56622851 0.56622851 0.56622851 ;
	setAttr ".cel[90].ep" 0.80428463220596313;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.82970291376113892;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.83498859405517578;
	setAttr ".cel[92].ec" -type "float3" 0.69462144 0.69462144 0.69462144 ;
	setAttr ".cel[93].ep" 0.83697926998138428;
	setAttr ".cel[93].ec" -type "float3" 0.92616194 0.92616194 0.92616194 ;
	setAttr ".cel[94].ep" 0.83931320905685425;
	setAttr ".cel[94].ec" -type "float3" 0.59274364 0.59274364 0.59274364 ;
	setAttr ".cel[95].ep" 0.84501075744628906;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.87753856182098389;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.88482040166854858;
	setAttr ".cel[97].ec" -type "float3" 0.67075574 0.67075574 0.67075574 ;
	setAttr ".cel[98].ep" 0.88756293058395386;
	setAttr ".cel[98].ec" -type "float3" 0.89434099 0.89434099 0.89434099 ;
	setAttr ".cel[99].ep" 0.8907783031463623;
	setAttr ".cel[99].ec" -type "float3" 0.57237822 0.57237822 0.57237822 ;
	setAttr ".cel[100].ep" 0.89862757921218872;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.91852658987045288;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.92371094226837158;
	setAttr ".cel[102].ec" -type "float3" 0.56167442 0.56167442 0.56167442 ;
	setAttr ".cel[103].ep" 0.92566347122192383;
	setAttr ".cel[103].ec" -type "float3" 0.74889916 0.74889916 0.74889916 ;
	setAttr ".cel[104].ep" 0.92795270681381226;
	setAttr ".cel[104].ec" -type "float3" 0.47929546 0.47929546 0.47929546 ;
	setAttr ".cel[105].ep" 0.93354105949401855;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.96916657686233521;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.97557759284973145;
	setAttr ".cel[107].ec" -type "float3" 0.69602537 0.69602537 0.69602537 ;
	setAttr ".cel[108].ep" 0.97799211740493774;
	setAttr ".cel[108].ec" -type "float3" 0.92803383 0.92803383 0.92803383 ;
	setAttr ".cel[109].ep" 0.98082292079925537;
	setAttr ".cel[109].ec" -type "float3" 0.59394163 0.59394163 0.59394163 ;
	setAttr ".cel[110].ep" 0.98773348331451416;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 1;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialCellarRiserSoftPatchX";
	rename -uid "E10A3638-4B48-2BA8-0583-CBB3F309EC24";
	setAttr -s 3 ".i1[2]"  -1.2942065;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserSoftPatchX0";
	rename -uid "F9B5C698-314F-A369-2807-32B7E98A764E";
	setAttr ".i2" 2.0483861401639101;
createNode multDL -n "MaterialCellarRiserSoftPatchX1";
	rename -uid "4A6DE26C-1744-CBB9-6F00-2082BF0609FE";
	setAttr ".i2" 0.14323711241093492;
createNode plusMinusAverage -n "MaterialCellarRiserSoftPatchY";
	rename -uid "B50193A5-D24E-9C35-975E-C3970A52B4FC";
	setAttr -s 3 ".i1[2]"  -0.15845677;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserSoftPatchY0";
	rename -uid "4545142B-6C4C-4F44-2843-FE94F0B11EA7";
	setAttr ".i2" -0.088187703848451704;
createNode multDL -n "MaterialCellarRiserSoftPatchY1";
	rename -uid "3F0C0E4B-9843-5945-312C-F8AC5B1DE4FA";
	setAttr ".i2" 1.2611429206824578;
createNode multDL -n "MaterialCellarRiserSoftPatchUU";
	rename -uid "578AACCC-B446-2BD5-9518-338706B4778A";
createNode multDL -n "MaterialCellarRiserSoftPatchVV";
	rename -uid "8B0C2800-574A-8B45-9BF7-60AADA5164F0";
createNode plusMinusAverage -n "MaterialCellarRiserSoftPatchRadius";
	rename -uid "687A3370-8740-7D9C-920A-CAA5856E1BF1";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserSoftPatchRadius0";
	rename -uid "937F7625-8440-E495-42AE-2CABE3970AD3";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserSoftPatchRadius1";
	rename -uid "961DEB84-A549-7F30-27F5-2685550CE71F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCellarRiserBoundary";
	rename -uid "2500FEE5-CD42-AAC2-475F-2B99BBDB81DE";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCellarRiserBoundary0";
	rename -uid "E0784657-FB4C-B8CA-59DA-57B153F7AF0F";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialCellarRiserBoundary1";
	rename -uid "8F5C26FF-0E4B-6DB4-AB53-58BD0634C37E";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialCellarRiserBoundary2";
	rename -uid "BE99DA43-7143-1502-77D4-B29828A9E53D";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialCellarRiserDisintegratedLimit";
	rename -uid "DE6EDA4E-104A-A065-F4D0-67AB95AA068B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserDisintegrated";
	rename -uid "A1CA3048-7A48-6428-E5AF-DB9BE621011C";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCellarRiserCarpentry";
	rename -uid "13B09165-2645-B3F0-6565-59BC98EC000C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCellarRiserCarpentry0";
	rename -uid "92458DEB-4C4F-7614-802A-C58562A96F80";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialCellarRiserCarpentry1";
	rename -uid "4D5B4EC9-E447-3D5A-12A2-B8A17A712D1B";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialCellarRiserCarpentry2";
	rename -uid "1522B8A2-A843-6F41-48C5-41AC18E5541F";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialCellarRiserCarpentry3";
	rename -uid "25F75B5A-B84C-5BEE-91BC-29842EC8357E";
	setAttr ".i2" 0.17;
createNode clamp -n "MaterialCellarRiserLongFractureLimit";
	rename -uid "C7A3E17C-DD4A-9F7E-32A3-9D826E70C693";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserLongFracture";
	rename -uid "D0C7675D-3948-8F40-BA46-29A4C219793B";
	setAttr ".in" 2;
	setAttr -s 57 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.025527354329824448;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.031175430864095688;
	setAttr ".cel[2].ec" -type "float3" 0.70463812 0.70463812 0.70463812 ;
	setAttr ".cel[3].ep" 0.033302627503871918;
	setAttr ".cel[3].ec" -type "float3" 0.9395175 0.9395175 0.9395175 ;
	setAttr ".cel[4].ep" 0.03579658642411232;
	setAttr ".cel[4].ec" -type "float3" 0.60129118 0.60129118 0.60129118 ;
	setAttr ".cel[5].ep" 0.041884772479534149;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.11344249546527863;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.12212277948856354;
	setAttr ".cel[7].ec" -type "float3" 0.51292324 0.51292324 0.51292324 ;
	setAttr ".cel[8].ep" 0.12539197504520416;
	setAttr ".cel[8].ec" -type "float3" 0.68389767 0.68389767 0.68389767 ;
	setAttr ".cel[9].ep" 0.12922483682632446;
	setAttr ".cel[9].ec" -type "float3" 0.43769452 0.43769452 0.43769452 ;
	setAttr ".cel[10].ep" 0.13858151435852051;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.20062144100666046;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.20950715243816376;
	setAttr ".cel[12].ec" -type "float3" 0.63930285 0.63930285 0.63930285 ;
	setAttr ".cel[13].ep" 0.21285371482372284;
	setAttr ".cel[13].ec" -type "float3" 0.85240376 0.85240376 0.85240376 ;
	setAttr ".cel[14].ep" 0.2167772650718689;
	setAttr ".cel[14].ec" -type "float3" 0.54553843 0.54553843 0.54553843 ;
	setAttr ".cel[15].ep" 0.22635535895824432;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.28965228796005249;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.29893031716346741;
	setAttr ".cel[17].ec" -type "float3" 0.52386463 0.52386463 0.52386463 ;
	setAttr ".cel[18].ep" 0.30242463946342468;
	setAttr ".cel[18].ec" -type "float3" 0.69848621 0.69848621 0.69848621 ;
	setAttr ".cel[19].ep" 0.30652144551277161;
	setAttr ".cel[19].ec" -type "float3" 0.44703117 0.44703117 0.44703117 ;
	setAttr ".cel[20].ep" 0.31652241945266724;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.40690597891807556;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.41304841637611389;
	setAttr ".cel[22].ec" -type "float3" 0.72087866 0.72087866 0.72087866 ;
	setAttr ".cel[23].ep" 0.41536182165145874;
	setAttr ".cel[23].ec" -type "float3" 0.96117151 0.96117151 0.96117151 ;
	setAttr ".cel[24].ep" 0.41807404160499573;
	setAttr ".cel[24].ec" -type "float3" 0.6151498 0.6151498 0.6151498 ;
	setAttr ".cel[25].ep" 0.42469513416290283;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.49499970674514771;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.50304025411605835;
	setAttr ".cel[27].ec" -type "float3" 0.69128358 0.69128358 0.69128358 ;
	setAttr ".cel[28].ep" 0.50606852769851685;
	setAttr ".cel[28].ec" -type "float3" 0.92171144 0.92171144 0.92171144 ;
	setAttr ".cel[29].ep" 0.50961887836456299;
	setAttr ".cel[29].ec" -type "float3" 0.58989531 0.58989531 0.58989531 ;
	setAttr ".cel[30].ep" 0.51828598976135254;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.58662939071655273;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.59214472770690918;
	setAttr ".cel[32].ec" -type "float3" 0.60414594 0.60414594 0.60414594 ;
	setAttr ".cel[33].ep" 0.59422194957733154;
	setAttr ".cel[33].ec" -type "float3" 0.80552799 0.80552799 0.80552799 ;
	setAttr ".cel[34].ep" 0.59665733575820923;
	setAttr ".cel[34].ec" -type "float3" 0.51553792 0.51553792 0.51553792 ;
	setAttr ".cel[35].ep" 0.60260242223739624;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.67084944248199463;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.67756640911102295;
	setAttr ".cel[37].ec" -type "float3" 0.67416078 0.67416078 0.67416078 ;
	setAttr ".cel[38].ep" 0.68009614944458008;
	setAttr ".cel[38].ec" -type "float3" 0.89888102 0.89888102 0.89888102 ;
	setAttr ".cel[39].ep" 0.68306207656860352;
	setAttr ".cel[39].ec" -type "float3" 0.57528389 0.57528389 0.57528389 ;
	setAttr ".cel[40].ep" 0.69030243158340454;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.74637115001678467;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.75317889451980591;
	setAttr ".cel[42].ec" -type "float3" 0.62305838 0.62305838 0.62305838 ;
	setAttr ".cel[43].ep" 0.75574284791946411;
	setAttr ".cel[43].ec" -type "float3" 0.8307445 0.8307445 0.8307445 ;
	setAttr ".cel[44].ep" 0.75874888896942139;
	setAttr ".cel[44].ec" -type "float3" 0.53167647 0.53167647 0.53167647 ;
	setAttr ".cel[45].ep" 0.7660871148109436;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.83961242437362671;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.84746778011322021;
	setAttr ".cel[47].ec" -type "float3" 0.65684021 0.65684021 0.65684021 ;
	setAttr ".cel[48].ep" 0.85042625665664673;
	setAttr ".cel[48].ec" -type "float3" 0.87578696 0.87578696 0.87578696 ;
	setAttr ".cel[49].ep" 0.85389482975006104;
	setAttr ".cel[49].ec" -type "float3" 0.56050366 0.56050366 0.56050366 ;
	setAttr ".cel[50].ep" 0.8623623251914978;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.95373064279556274;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.959117591381073;
	setAttr ".cel[52].ec" -type "float3" 0.62253082 0.62253082 0.62253082 ;
	setAttr ".cel[53].ep" 0.96114647388458252;
	setAttr ".cel[53].ec" -type "float3" 0.83004111 0.83004111 0.83004111 ;
	setAttr ".cel[54].ep" 0.96352511644363403;
	setAttr ".cel[54].ec" -type "float3" 0.53122628 0.53122628 0.53122628 ;
	setAttr ".cel[55].ep" 0.96933186054229736;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 1;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialCellarRiserShortFractureLimit";
	rename -uid "D2A9441A-C048-396C-F27A-2C84833524B1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserShortFracture";
	rename -uid "300B35E5-314A-114B-67FB-18AA1B71E5D0";
	setAttr ".in" 2;
	setAttr -s 32 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.042981181293725967;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.058126647025346756;
	setAttr ".cel[2].ec" -type "float3" 0.68734759 0.68734759 0.68734759 ;
	setAttr ".cel[3].ep" 0.06383078545331955;
	setAttr ".cel[3].ec" -type "float3" 0.91646343 0.91646343 0.91646343 ;
	setAttr ".cel[4].ep" 0.07051839679479599;
	setAttr ".cel[4].ec" -type "float3" 0.58653659 0.58653659 0.58653659 ;
	setAttr ".cel[5].ep" 0.086844027042388916;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.24365264177322388;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.2533988356590271;
	setAttr ".cel[7].ec" -type "float3" 0.62063503 0.62063503 0.62063503 ;
	setAttr ".cel[8].ep" 0.25706946849822998;
	setAttr ".cel[8].ec" -type "float3" 0.82751334 0.82751334 0.82751334 ;
	setAttr ".cel[9].ep" 0.26137298345565796;
	setAttr ".cel[9].ec" -type "float3" 0.52960855 0.52960855 0.52960855 ;
	setAttr ".cel[10].ep" 0.27187860012054443;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.41722944378852844;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.43090260028839111;
	setAttr ".cel[12].ec" -type "float3" 0.68031138 0.68031138 0.68031138 ;
	setAttr ".cel[13].ep" 0.43605223298072815;
	setAttr ".cel[13].ec" -type "float3" 0.90708184 0.90708184 0.90708184 ;
	setAttr ".cel[14].ep" 0.44208970665931702;
	setAttr ".cel[14].ec" -type "float3" 0.58053237 0.58053237 0.58053237 ;
	setAttr ".cel[15].ep" 0.45682829618453979;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.59363353252410889;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.60394394397735596;
	setAttr ".cel[17].ec" -type "float3" 0.69056064 0.69056064 0.69056064 ;
	setAttr ".cel[18].ep" 0.60782706737518311;
	setAttr ".cel[18].ec" -type "float3" 0.92074752 0.92074752 0.92074752 ;
	setAttr ".cel[19].ep" 0.61237972974777222;
	setAttr ".cel[19].ec" -type "float3" 0.5892784 0.5892784 0.5892784 ;
	setAttr ".cel[20].ep" 0.623493492603302;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.74007695913314819;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.75525778532028198;
	setAttr ".cel[22].ec" -type "float3" 0.67796862 0.67796862 0.67796862 ;
	setAttr ".cel[23].ep" 0.76097524166107178;
	setAttr ".cel[23].ec" -type "float3" 0.9039582 0.9039582 0.9039582 ;
	setAttr ".cel[24].ep" 0.76767843961715698;
	setAttr ".cel[24].ec" -type "float3" 0.57853323 0.57853323 0.57853323 ;
	setAttr ".cel[25].ep" 0.78404217958450317;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.91247314214706421;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.9218062162399292;
	setAttr ".cel[27].ec" -type "float3" 0.56551129 0.56551129 0.56551129 ;
	setAttr ".cel[28].ep" 0.92532128095626831;
	setAttr ".cel[28].ec" -type "float3" 0.75401503 0.75401503 0.75401503 ;
	setAttr ".cel[29].ep" 0.92944240570068359;
	setAttr ".cel[29].ec" -type "float3" 0.48256961 0.48256961 0.48256961 ;
	setAttr ".cel[30].ep" 0.93950271606445312;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 1;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialCellarRiserArrestedLimit";
	rename -uid "761D73DA-6846-7854-0596-9CAF95F5014B";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserArrested";
	rename -uid "544A47EE-E04F-9DED-576E-90A42315D5E0";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.46000000834465027;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialCellarRiserBrittle";
	rename -uid "975A500A-834D-AB82-2C37-5A9F7C7924D8";
createNode max -n "MaterialCellarRiserBrittleLines";
	rename -uid "14AE270B-2547-5FCF-62BF-3AB76AD0DCBD";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode clamp -n "MaterialCellarRiserLipsLimit";
	rename -uid "B9D1A62B-9249-79B9-EEE6-64A8A22E12CE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserLips";
	rename -uid "5426BCDA-8D40-F2EB-682C-6E9FA7F41FE8";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.16699999570846558;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[3].ep" 0.56999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCellarRiserCore";
	rename -uid "265AF585-C74B-594F-5813-D4844B366154";
	setAttr -s 5 ".i1[4]"  0.17;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCellarRiserCore0";
	rename -uid "D3C0C0DE-3D41-9B60-BC8A-6D9EC54DBDED";
	setAttr ".i2" 0.54;
createNode multDL -n "MaterialCellarRiserCore1";
	rename -uid "2B2CE771-1F4D-9F40-05CF-B985B7425C27";
	setAttr ".i2" -0.5;
createNode multDL -n "MaterialCellarRiserCore2";
	rename -uid "7E6FF9A1-EE41-A45A-DDAD-82809D28D5CD";
	setAttr ".i2" 0.117;
createNode multDL -n "MaterialCellarRiserCore3";
	rename -uid "F18627E9-D742-E484-84E3-1797811FAF48";
	setAttr ".i2" 0.084;
createNode plusMinusAverage -n "MaterialCellarRiserUnseated";
	rename -uid "BD744287-B743-AA68-E5C1-55AF28D1F18B";
	setAttr -s 5 ".i1[4]"  0.51999998;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCellarRiserUnseated0";
	rename -uid "3310F0C6-0F46-8EB5-6EEE-D2A88887ED3B";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialCellarRiserUnseated1";
	rename -uid "6BBC9B42-DB47-6452-C75B-5299187434B3";
	setAttr ".i2" -0.59;
createNode multDL -n "MaterialCellarRiserUnseated2";
	rename -uid "672FA1DD-2543-1824-CB2C-2F900BF8058D";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialCellarRiserUnseated3";
	rename -uid "8FC46F32-714D-3067-26C4-91BDB6B1017C";
	setAttr ".i2" 0.061;
createNode plusMinusAverage -n "MaterialCellarRiserPoles";
	rename -uid "27FF3CE0-D54F-2DD2-A94A-11BEBBFA9E7B";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCellarRiserPoles0";
	rename -uid "439CE06D-AE48-F91A-940F-E5AC08D10CC0";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialCellarRiserPoles1";
	rename -uid "B89ED04A-9148-24FA-97B4-349F140A9818";
	setAttr ".i2" 0.16;
createNode multDL -n "MaterialCellarRiserPoles2";
	rename -uid "6270DEE0-BB49-0C62-FC39-149689629E99";
	setAttr ".i2" 0.43;
createNode plusMinusAverage -n "MaterialCellarRiserOldBoard";
	rename -uid "7F5368BE-C94F-EBAB-111D-778F4A6E2286";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialCellarRiserOldBoard0";
	rename -uid "8E3E1ACB-0640-A719-5AFB-6E8953454ED7";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialCellarRiserFibres";
	rename -uid "C8F95423-E54A-C4AE-3F0F-29AB7BA91821";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserFibres0";
	rename -uid "B5EEC8E4-8D43-8FC3-8873-FE9A684DEE74";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialCellarRiserFibres1";
	rename -uid "3B0D5F0B-934E-E4BF-B377-488E73952E08";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialCellarRiserStainDifference";
	rename -uid "2B837AA3-F347-DA58-27F3-3A928D898958";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserStainDifference0";
	rename -uid "AC0C6495-3B42-927C-8D0F-4A8CAE2DE934";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserStainDifference1";
	rename -uid "0F8DDA6B-B949-FE7C-CE4E-CE8F2893B15E";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCellarRiserStainAmount";
	rename -uid "EFAB2D57-8A48-843B-C684-FDA6F2DA81F3";
createNode plusMinusAverage -n "MaterialCellarRiserStain";
	rename -uid "C330E083-F546-343D-3426-D18B87282640";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserStain0";
	rename -uid "03754BE6-4A45-EEC3-988A-ED9CCF654262";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserStain1";
	rename -uid "91CCD944-1741-BFF7-27F3-F789354DE15C";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCellarRiserFibrousDamageDifference";
	rename -uid "3048E6D2-6C48-6FD1-D214-1494DA7FA70D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserFibrousDamageDifference0";
	rename -uid "EE29C5A5-F44C-6A81-138E-2187C93E3799";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserFibrousDamageDifference1";
	rename -uid "AE9CD762-E945-CA66-B132-9A9278EB2CFF";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCellarRiserFibrousDamageAmount";
	rename -uid "80671F42-2D42-30B8-A8FF-C69354616DA3";
createNode plusMinusAverage -n "MaterialCellarRiserFibrousDamage";
	rename -uid "3FB1DE12-F246-020C-F02E-20861F105EAE";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserFibrousDamage0";
	rename -uid "118FE087-3A4A-2420-04EC-7FB9F80A6532";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserFibrousDamage1";
	rename -uid "40F6BF6B-DE45-FFB1-DDCF-D0981F34B526";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCellarRiserLossOfFinishDifference";
	rename -uid "A8BC8B47-8243-AC98-2E43-0C931326EAFE";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserLossOfFinishDifference0";
	rename -uid "53370AAD-DF4E-EC91-115E-FCAD40DEC971";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserLossOfFinishDifference1";
	rename -uid "1062D2E0-1448-3550-3180-7DB19EDCC458";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCellarRiserLossOfFinishAmount";
	rename -uid "605B675D-6B44-194B-E2FD-059184F57D47";
createNode plusMinusAverage -n "MaterialCellarRiserLossOfFinish";
	rename -uid "2E0E27F6-AC43-FD50-BFF5-35A43922706B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCellarRiserLossOfFinish0";
	rename -uid "BA3F18C6-474C-0DA2-CB76-6FAE77B7B3A5";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCellarRiserLossOfFinish1";
	rename -uid "F7AB394C-3A43-388B-22A2-1FA66815F4F9";
	setAttr ".i2" 1;
createNode clamp -n "MaterialCellarRiserColourInputLimit";
	rename -uid "45CD4C82-1E44-934A-5E32-2299822C549F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCellarRiserReliefInputLimit";
	rename -uid "5A6EC6D4-CA4E-EEEE-4E4B-A29FB6CFDAC1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCellarRiserFinishInputLimit";
	rename -uid "59D70E78-5948-EAD2-326A-15973C167DFE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCellarRiserBody";
	rename -uid "38831FD1-334F-69A0-6B58-D7AF04596BD3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.0051815165 0.0036765074 0.0024282159 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.015208514 0.006048833 0.004024717 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.068478167 0.026241222 0.013702083 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.28744084 0.12477182 0.063010015 ;
createNode ramp -n "MaterialCellarRiserFinish";
	rename -uid "4C0D23A9-F746-57CD-0073-6AA514A57A2C";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.52749997 0.52749997 0.52749997 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.315 0.315 0.315 ;
createNode ramp -n "MaterialCellarRiserFieldSection";
	rename -uid "72C541A0-CD49-BB08-A999-57B5E4494F8B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCellarRiser";
	rename -uid "D42A7C0A-244C-0A5E-BB4A-049584CA9110";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 17.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.272 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 57.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 2.37 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.184 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4500000476837158;
	setAttr ".specular_anisotropy" 0.28999999165534973;
	setAttr ".subsurface" 0.059999998658895493;
	setAttr ".subsurface_scale" 0.040000000000000008;
	setAttr ".coat" 0.075999997556209564;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [9.1, 17.8, 0.272], \"componentUuid\": \"8ebf6979-ccdb-50cd-90c2-f10674c0ef52\", \"composition\": \"Oak with damaged earlywood\", \"depthCm\": 0.272, \"digest\": \"b45e31fe16ba3a276c490483eb5687f6857c68e12d94a2a2220fb8a130e91190\", \"domain\": \"surfaceHeight\", \"evidence\": \"A local wet area remains dark beside the intact board. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"Dark wet decay\", \"fineMm\": 0.184, \"finish\": \"Dark damp centre with narrow semi-gloss ridges\", \"heightCm\": 17.8, \"high\": 0.74, \"ior\": 1.45, \"key\": \"CellarRiser\", \"largeMm\": 57.4, \"layerUuid\": \"668dc30a-6095-512d-ac64-96c7abdae19b\", \"liquid\": false, \"low\": 0.315, \"midMm\": 2.37, \"name\": \"Cellar stair, darkened foot\", \"objectUuid\": \"4e3b5315-b73d-5453-837d-dd0372c6cf09\", \"offset\": 0.62, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Enclosed end of an oak stair below grade\", \"placementRules\": {\"opposite\": null, \"phase\": \"formerly wet\", \"pores\": \"unresolved\", \"position\": [0.62, 0.169, 0.487, 0.791], \"profile\": {\"angle\": 4, \"count\": 11, \"cut\": 0.11, \"ends\": 6, \"warp\": 0.109}, \"seat\": \"852a0393-46c3-527b-afcf-bfa76e5ea6e9\", \"side\": 1, \"support\": {\"asset\": \"Oak\", \"book\": \"Courses\", \"digest\": \"b5ad613303afe66f58968c7f94632ba781b71e21cb80c27ad3ecca40d969699b\", \"kind\": \"support\", \"uuid\": \"0d09f121-0ee2-5aca-ae5f-6c734f8787ea\"}}, \"process\": \"study_fungus_split\", \"runs\": 11, \"settings\": {\"anisotropy\": 0.29, \"coat\": 0.076, \"subsurface\": 0.06, \"subsurfaceMm\": 0.4}, \"sources\": [\"https://www.spab.org.uk/advice/timber-decaying-fungi\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Long scoring and short lateral divisions\", \"tones\": [\"100c08\", \"21120d\", \"4a2d1f\", \"926347\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"16223201-fbbf-57a1-b470-b9530a0a3d9d\", \"warpFraction\": 0.109, \"widthCm\": 9.1}");
createNode bump2d -n "MaterialCellarRiserImpression";
	rename -uid "2C17D527-DE4A-F9ED-4DD3-D58B11EF7FDB";
	setAttr ".bd" 0.2720000147819519;
createNode shadingEngine -n "MaterialCellarRiserCasting";
	rename -uid "D8855E93-CC47-B450-FCCC-5C91135AFA96";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "15F66271-8B4C-DC8F-5B46-81A377F2D143";
createNode polyCube -n "polyCube3";
	rename -uid "0EF7FD40-9C4C-AD08-0329-08AE5E2909D8";
	setAttr ".w" 9.1;
	setAttr ".h" 2.002;
	setAttr ".d" 17.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel3";
	rename -uid "B3DA53BD-EA4A-54A3-F899-5AB4E6CF1460";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCellarRiserRead";
	rename -uid "F21D6F75-5140-3D54-47AC-EF9391BB0272";
	setAttr ".i1" -type "float3" 0.52586871 0.51537228 1 ;
createNode ramp -n "MaterialCaskFootBreadth";
	rename -uid "91D3F954-4E43-641A-23DD-DB8068A3AF09";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCaskFootBreadthFrame";
	rename -uid "30B2700A-A840-380C-5EE5-77AE7A068C44";
createNode ramp -n "MaterialCaskFootLength";
	rename -uid "DCC11266-7F42-BB96-1EE3-F7B54A041A70";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialCaskFootLengthFrame";
	rename -uid "5B0C9EC9-D040-E405-E558-73A2537A6B19";
createNode noise -n "MaterialCaskFootColourCloud";
	rename -uid "8C701430-574D-2465-A600-53BB80D68459";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCaskFootColourCloudMatrix";
	rename -uid "FBE8D20E-A84E-7289-89FE-068D5963698B";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.53051758 0.8500824 ;
createNode noise -n "MaterialCaskFootVelour";
	rename -uid "F3BA3C9D-7044-665C-1690-70AAE5392240";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 27;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCaskFootVelourMatrix";
	rename -uid "0D10A37A-2B4A-DC7B-F968-5EB0045453B9";
	setAttr ".of" -type "float2" 0.45837402 0.42298889 ;
createNode noise -n "MaterialCaskFootFinalTooth";
	rename -uid "5C786BE4-D946-9506-9862-E6B2AB2ABC26";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCaskFootFinalToothMatrix";
	rename -uid "EED3BDF5-BA4D-A22E-2330-FCAEA7CBFA86";
	setAttr ".re" -type "float2" 771 947 ;
	setAttr ".of" -type "float2" 0.1960144 0.53643799 ;
createNode noise -n "MaterialCaskFootWoodRuns";
	rename -uid "61C199CB-484E-EEA7-5407-7D881511E6BF";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 6;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCaskFootWoodRunsMatrix";
	rename -uid "AB6BDF47-D24E-EC35-AE04-F2BE95C46B6E";
	setAttr ".re" -type "float2" 12 1 ;
	setAttr ".of" -type "float2" 0.84220886 0.50222778 ;
	setAttr ".r" -5;
createNode noise -n "MaterialCaskFootSkips";
	rename -uid "E3302D03-5749-DE01-B147-3991CC24664B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialCaskFootSkipsMatrix";
	rename -uid "EFAB18CA-BB4F-3AC0-0F30-3388DE2613B5";
	setAttr ".re" -type "float2" 297 19 ;
	setAttr ".of" -type "float2" 0.32817078 0.29014587 ;
	setAttr ".r" -5;
createNode noise -n "MaterialCaskFootKnotRotation";
	rename -uid "3CD01388-B74E-7C75-FC89-EB8E9BF975B3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialCaskFootKnotRotationMatrix";
	rename -uid "4E99BC39-4147-D53C-DE35-839096196E2B";
	setAttr ".re" -type "float2" 2 1 ;
	setAttr ".of" -type "float2" 0.088684082 0.60020447 ;
createNode plusMinusAverage -n "MaterialCaskFootVerticalWander";
	rename -uid "B3196887-D241-BA4D-8CC3-4C891FD2874C";
	setAttr -s 4 ".i1[3]"  -0.066040002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCaskFootVerticalWander0";
	rename -uid "5B8FD2E5-8046-C0CA-58F2-21A35D5DC306";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootVerticalWander1";
	rename -uid "32253E42-194E-3A7C-1651-A5A8BACD6CF9";
	setAttr ".i2" 0.11684000000000001;
createNode multDL -n "MaterialCaskFootVerticalWander2";
	rename -uid "E1DEFC5C-C34D-E3C4-5F04-CE898916F1E2";
	setAttr ".i2" 0.01524;
createNode plusMinusAverage -n "MaterialCaskFootCrossBreak";
	rename -uid "BA8C207B-A04C-D750-E58E-33AA21DE48F8";
	setAttr -s 4 ".i1[3]"  -0.04318;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCaskFootCrossBreak0";
	rename -uid "D5835CA3-4746-2AC5-B607-9093645D81F0";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootCrossBreak1";
	rename -uid "00A56F36-2348-3931-D363-E6AE23AA6355";
	setAttr ".i2" 0.07493;
createNode multDL -n "MaterialCaskFootCrossBreak2";
	rename -uid "D35EC13D-2344-EE04-081A-97843EE326EE";
	setAttr ".i2" 0.01143;
createNode clamp -n "MaterialCaskFootEarlywoodLimit";
	rename -uid "7753D021-584B-0805-357C-1296F47510D1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootEarlywood";
	rename -uid "6F8971E1-C249-032B-EBD1-ED825BD354DB";
	setAttr ".in" 2;
	setAttr -s 72 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.022150130942463875;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.029488153755664825;
	setAttr ".cel[2].ec" -type "float3" 0.70390934 0.70390934 0.70390934 ;
	setAttr ".cel[3].ep" 0.03225182369351387;
	setAttr ".cel[3].ec" -type "float3" 0.93854576 0.93854576 0.93854576 ;
	setAttr ".cel[4].ep" 0.035491988062858582;
	setAttr ".cel[4].ec" -type "float3" 0.60066926 0.60066926 0.60066926 ;
	setAttr ".cel[5].ep" 0.043401807546615601;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.10397800803184509;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.11266028881072998;
	setAttr ".cel[7].ec" -type "float3" 0.60538495 0.60538495 0.60538495 ;
	setAttr ".cel[8].ep" 0.11593023687601089;
	setAttr ".cel[8].ec" -type "float3" 0.80717987 0.80717987 0.80717987 ;
	setAttr ".cel[9].ep" 0.11976397037506104;
	setAttr ".cel[9].ec" -type "float3" 0.51659513 0.51659513 0.51659513 ;
	setAttr ".cel[10].ep" 0.12912279367446899;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.17163300514221191;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.18303443491458893;
	setAttr ".cel[12].ec" -type "float3" 0.57482916 0.57482916 0.57482916 ;
	setAttr ".cel[13].ep" 0.18732847273349762;
	setAttr ".cel[13].ec" -type "float3" 0.76643884 0.76643884 0.76643884 ;
	setAttr ".cel[14].ep" 0.19236287474632263;
	setAttr ".cel[14].ec" -type "float3" 0.49052086 0.49052086 0.49052086 ;
	setAttr ".cel[15].ep" 0.20465271174907684;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.23535080254077911;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.24319174885749817;
	setAttr ".cel[17].ec" -type "float3" 0.56820852 0.56820852 0.56820852 ;
	setAttr ".cel[18].ep" 0.24614483118057251;
	setAttr ".cel[18].ec" -type "float3" 0.75761133 0.75761133 0.75761133 ;
	setAttr ".cel[19].ep" 0.24960707128047943;
	setAttr ".cel[19].ec" -type "float3" 0.48487124 0.48487124 0.48487124 ;
	setAttr ".cel[20].ep" 0.25805899500846863;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.31707048416137695;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.32828125357627869;
	setAttr ".cel[22].ec" -type "float3" 0.71343398 0.71343398 0.71343398 ;
	setAttr ".cel[23].ep" 0.33250346779823303;
	setAttr ".cel[23].ec" -type "float3" 0.95124531 0.95124531 0.95124531 ;
	setAttr ".cel[24].ep" 0.337453693151474;
	setAttr ".cel[24].ec" -type "float3" 0.60879695 0.60879695 0.60879695 ;
	setAttr ".cel[25].ep" 0.34953799843788147;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.37275886535644531;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.38129797577857971;
	setAttr ".cel[27].ec" -type "float3" 0.6558038 0.6558038 0.6558038 ;
	setAttr ".cel[28].ep" 0.38451400399208069;
	setAttr ".cel[28].ec" -type "float3" 0.87440509 0.87440509 0.87440509 ;
	setAttr ".cel[29].ep" 0.38828450441360474;
	setAttr ".cel[29].ec" -type "float3" 0.55961925 0.55961925 0.55961925 ;
	setAttr ".cel[30].ep" 0.39748898148536682;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.4492504894733429;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.45891416072845459;
	setAttr ".cel[32].ec" -type "float3" 0.62371063 0.62371063 0.62371063 ;
	setAttr ".cel[33].ep" 0.46255373954772949;
	setAttr ".cel[33].ec" -type "float3" 0.8316142 0.8316142 0.8316142 ;
	setAttr ".cel[34].ep" 0.46682080626487732;
	setAttr ".cel[34].ec" -type "float3" 0.53223312 0.53223312 0.53223312 ;
	setAttr ".cel[35].ep" 0.4772375226020813;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.52141410112380981;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.53112149238586426;
	setAttr ".cel[37].ec" -type "float3" 0.62263089 0.62263089 0.62263089 ;
	setAttr ".cel[38].ep" 0.53477758169174194;
	setAttr ".cel[38].ec" -type "float3" 0.83017451 0.83017451 0.83017451 ;
	setAttr ".cel[39].ep" 0.53906393051147461;
	setAttr ".cel[39].ec" -type "float3" 0.53131169 0.53131169 0.53131169 ;
	setAttr ".cel[40].ep" 0.54952782392501831;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.60392028093338013;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.6152728796005249;
	setAttr ".cel[42].ec" -type "float3" 0.5278191 0.5278191 0.5278191 ;
	setAttr ".cel[43].ep" 0.61954855918884277;
	setAttr ".cel[43].ec" -type "float3" 0.70375878 0.70375878 0.70375878 ;
	setAttr ".cel[44].ep" 0.6245613694190979;
	setAttr ".cel[44].ec" -type "float3" 0.45040563 0.45040563 0.45040563 ;
	setAttr ".cel[45].ep" 0.63679862022399902;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.66891145706176758;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.67797493934631348;
	setAttr ".cel[47].ec" -type "float3" 0.51333922 0.51333922 0.51333922 ;
	setAttr ".cel[48].ep" 0.68138843774795532;
	setAttr ".cel[48].ec" -type "float3" 0.6844523 0.6844523 0.6844523 ;
	setAttr ".cel[49].ep" 0.68539047241210938;
	setAttr ".cel[49].ec" -type "float3" 0.4380495 0.4380495 0.4380495 ;
	setAttr ".cel[50].ep" 0.6951601505279541;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.73190432786941528;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.73956060409545898;
	setAttr ".cel[52].ec" -type "float3" 0.6770395 0.6770395 0.6770395 ;
	setAttr ".cel[53].ep" 0.74244409799575806;
	setAttr ".cel[53].ec" -type "float3" 0.90271932 0.90271932 0.90271932 ;
	setAttr ".cel[54].ep" 0.74582481384277344;
	setAttr ".cel[54].ec" -type "float3" 0.57774037 0.57774037 0.57774037 ;
	setAttr ".cel[55].ep" 0.75407767295837402;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.81384497880935669;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.82247519493103027;
	setAttr ".cel[57].ec" -type "float3" 0.55419874 0.55419874 0.55419874 ;
	setAttr ".cel[58].ep" 0.82572555541992188;
	setAttr ".cel[58].ec" -type "float3" 0.73893166 0.73893166 0.73893166 ;
	setAttr ".cel[59].ep" 0.8295363187789917;
	setAttr ".cel[59].ec" -type "float3" 0.47291628 0.47291628 0.47291628 ;
	setAttr ".cel[60].ep" 0.83883899450302124;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.89031189680099487;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.90138870477676392;
	setAttr ".cel[62].ec" -type "float3" 0.66089267 0.66089267 0.66089267 ;
	setAttr ".cel[63].ep" 0.90556049346923828;
	setAttr ".cel[63].ec" -type "float3" 0.88119024 0.88119024 0.88119024 ;
	setAttr ".cel[64].ep" 0.91045159101486206;
	setAttr ".cel[64].ec" -type "float3" 0.56396174 0.56396174 0.56396174 ;
	setAttr ".cel[65].ep" 0.92239153385162354;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.94691818952560425;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.95622718334197998;
	setAttr ".cel[67].ec" -type "float3" 0.64690506 0.64690506 0.64690506 ;
	setAttr ".cel[68].ep" 0.95973318815231323;
	setAttr ".cel[68].ec" -type "float3" 0.86254007 0.86254007 0.86254007 ;
	setAttr ".cel[69].ep" 0.96384364366531372;
	setAttr ".cel[69].ec" -type "float3" 0.55202568 0.55202568 0.55202568 ;
	setAttr ".cel[70].ep" 0.97387802600860596;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 1;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialCaskFootSoftPatchX";
	rename -uid "55C39E4D-7341-6730-E7D3-F3A782AA3C23";
	setAttr -s 3 ".i1[2]"  -0.78820813;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootSoftPatchX0";
	rename -uid "375E623E-9D46-EC5A-F9BD-D995D9116257";
	setAttr ".i2" 1.4890802662058975;
createNode multDL -n "MaterialCaskFootSoftPatchX1";
	rename -uid "BB8A3FFE-3840-45E8-A8ED-90859486BFE2";
	setAttr ".i2" -0.1302776423731811;
createNode plusMinusAverage -n "MaterialCaskFootSoftPatchY";
	rename -uid "A6329BC0-C14F-E5C5-1CAD-E9999D6A1EFA";
	setAttr -s 3 ".i1[2]"  -0.18471588;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootSoftPatchY0";
	rename -uid "8C141CFB-8142-DFD9-7C35-D28049AC14AD";
	setAttr ".i2" 0.18233418984865726;
createNode multDL -n "MaterialCaskFootSoftPatchY1";
	rename -uid "7C05D097-AB40-7BFF-C4C0-11B006BEADC9";
	setAttr ".i2" 2.0840893265517688;
createNode multDL -n "MaterialCaskFootSoftPatchUU";
	rename -uid "D0C3FEC0-A344-BD2F-8046-719061F90C1A";
createNode multDL -n "MaterialCaskFootSoftPatchVV";
	rename -uid "2608F980-D944-1C00-565C-2C91DFC4AB6A";
createNode plusMinusAverage -n "MaterialCaskFootSoftPatchRadius";
	rename -uid "62C4BCF4-CD46-FD17-C910-74BC1B79406D";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootSoftPatchRadius0";
	rename -uid "3F9CAA24-524F-EA85-B1C2-49AA9A81ABAC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootSoftPatchRadius1";
	rename -uid "AA39CD74-6C47-418C-6374-4089612C58EE";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCaskFootBoundary";
	rename -uid "A2C12834-D74F-7473-6824-899478CB6304";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCaskFootBoundary0";
	rename -uid "4360C2EB-CB41-6E43-8A8B-FAA2255820FD";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialCaskFootBoundary1";
	rename -uid "AD642BA6-BC45-8EBD-41B0-C4B6BE485DB3";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialCaskFootBoundary2";
	rename -uid "8BC11A27-5E45-7E24-3CA0-B1B63ADD7294";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialCaskFootDisintegratedLimit";
	rename -uid "DE10622A-674A-4C4E-70B0-25A5AF8A9D1F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootDisintegrated";
	rename -uid "DDD046E6-194E-CF58-2A8B-67B865EDC2CD";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCaskFootCarpentry";
	rename -uid "2618E9B7-2442-70C9-791B-228059B60A51";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCaskFootCarpentry0";
	rename -uid "27C5BED9-224D-BD63-5828-7A9BB459D8DE";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialCaskFootCarpentry1";
	rename -uid "01925B38-054B-8DA1-6662-2E9ABDA1CD19";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialCaskFootCarpentry2";
	rename -uid "EDFD7B02-0546-9741-42D0-A4B9CC7FCA7D";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialCaskFootCarpentry3";
	rename -uid "D21CE4D3-604D-84E2-1E7B-E79D65B53E60";
	setAttr ".i2" 0.17;
createNode clamp -n "MaterialCaskFootLongFractureLimit";
	rename -uid "CB494798-8249-573B-E56F-E08D60426CE3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootLongFracture";
	rename -uid "1D675379-4042-7096-9DAE-D1AF25BCA128";
	setAttr ".in" 2;
	setAttr -s 37 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.025455258786678314;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.040308196097612381;
	setAttr ".cel[2].ec" -type "float3" 0.70041835 0.70041835 0.70041835 ;
	setAttr ".cel[3].ep" 0.045902159065008163;
	setAttr ".cel[3].ec" -type "float3" 0.93389118 0.93389118 0.93389118 ;
	setAttr ".cel[4].ep" 0.052460599690675735;
	setAttr ".cel[4].ec" -type "float3" 0.59769034 0.59769034 0.59769034 ;
	setAttr ".cel[5].ep" 0.06847091019153595;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.2051156610250473;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.22685359418392181;
	setAttr ".cel[7].ec" -type "float3" 0.65114439 0.65114439 0.65114439 ;
	setAttr ".cel[8].ep" 0.23504060506820679;
	setAttr ".cel[8].ec" -type "float3" 0.86819249 0.86819249 0.86819249 ;
	setAttr ".cel[9].ep" 0.24463917315006256;
	setAttr ".cel[9].ec" -type "float3" 0.5556432 0.5556432 0.5556432 ;
	setAttr ".cel[10].ep" 0.26807099580764771;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.35992974042892456;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.37758976221084595;
	setAttr ".cel[12].ec" -type "float3" 0.66870916 0.66870916 0.66870916 ;
	setAttr ".cel[13].ep" 0.38424092531204224;
	setAttr ".cel[13].ec" -type "float3" 0.89161223 0.89161223 0.89161223 ;
	setAttr ".cel[14].ep" 0.39203885197639465;
	setAttr ".cel[14].ec" -type "float3" 0.5706318 0.5706318 0.5706318 ;
	setAttr ".cel[15].ep" 0.41107499599456787;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.47572550177574158;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.49097007513046265;
	setAttr ".cel[17].ec" -type "float3" 0.70642149 0.70642149 0.70642149 ;
	setAttr ".cel[18].ep" 0.49671155214309692;
	setAttr ".cel[18].ec" -type "float3" 0.94189531 0.94189531 0.94189531 ;
	setAttr ".cel[19].ep" 0.50344294309616089;
	setAttr ".cel[19].ec" -type "float3" 0.60281301 0.60281301 0.60281301 ;
	setAttr ".cel[20].ep" 0.51987540721893311;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.62615066766738892;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.63940471410751343;
	setAttr ".cel[22].ec" -type "float3" 0.56687766 0.56687766 0.56687766 ;
	setAttr ".cel[23].ep" 0.64439654350280762;
	setAttr ".cel[23].ec" -type "float3" 0.75583684 0.75583684 0.75583684 ;
	setAttr ".cel[24].ep" 0.6502489447593689;
	setAttr ".cel[24].ec" -type "float3" 0.48373559 0.48373559 0.48373559 ;
	setAttr ".cel[25].ep" 0.66453582048416138;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.75979727506637573;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.77501356601715088;
	setAttr ".cel[27].ec" -type "float3" 0.58646524 0.58646524 0.58646524 ;
	setAttr ".cel[28].ep" 0.78074437379837036;
	setAttr ".cel[28].ec" -type "float3" 0.78195363 0.78195363 0.78195363 ;
	setAttr ".cel[29].ep" 0.78746318817138672;
	setAttr ".cel[29].ec" -type "float3" 0.50045031 0.50045031 0.50045031 ;
	setAttr ".cel[30].ep" 0.80386513471603394;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.92050957679748535;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.93759214878082275;
	setAttr ".cel[32].ec" -type "float3" 0.53113693 0.53113693 0.53113693 ;
	setAttr ".cel[33].ep" 0.94402581453323364;
	setAttr ".cel[33].ec" -type "float3" 0.70818257 0.70818257 0.70818257 ;
	setAttr ".cel[34].ep" 0.95156878232955933;
	setAttr ".cel[34].ec" -type "float3" 0.45323682 0.45323682 0.45323682 ;
	setAttr ".cel[35].ep" 0.96998244524002075;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 1;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialCaskFootShortFractureLimit";
	rename -uid "E7309342-7843-3CBE-F817-CBA113F6C9C9";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootShortFracture";
	rename -uid "F9DA6232-A648-0A0D-3D9B-8C83F56C59A1";
	setAttr ".in" 2;
	setAttr -s 42 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.034785300493240356;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.048104174435138702;
	setAttr ".cel[2].ec" -type "float3" 0.52265316 0.52265316 0.52265316 ;
	setAttr ".cel[3].ep" 0.053120370954275131;
	setAttr ".cel[3].ec" -type "float3" 0.69687086 0.69687086 0.69687086 ;
	setAttr ".cel[4].ep" 0.059001430869102478;
	setAttr ".cel[4].ec" -type "float3" 0.44599736 0.44599736 0.44599736 ;
	setAttr ".cel[5].ep" 0.073358140885829926;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.17741028964519501;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.19336579740047455;
	setAttr ".cel[7].ec" -type "float3" 0.67575675 0.67575675 0.67575675 ;
	setAttr ".cel[8].ep" 0.19937501847743988;
	setAttr ".cel[8].ec" -type "float3" 0.90100896 0.90100896 0.90100896 ;
	setAttr ".cel[9].ep" 0.20642031729221344;
	setAttr ".cel[9].ec" -type "float3" 0.57664573 0.57664573 0.57664573 ;
	setAttr ".cel[10].ep" 0.22361910343170166;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.27859210968017578;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.29279720783233643;
	setAttr ".cel[12].ec" -type "float3" 0.58030564 0.58030564 0.58030564 ;
	setAttr ".cel[13].ep" 0.29814720153808594;
	setAttr ".cel[13].ec" -type "float3" 0.77374083 0.77374083 0.77374083 ;
	setAttr ".cel[14].ep" 0.30441957712173462;
	setAttr ".cel[14].ec" -type "float3" 0.49519414 0.49519414 0.49519414 ;
	setAttr ".cel[15].ep" 0.31973156332969666;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.4080716073513031;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.42212006449699402;
	setAttr ".cel[17].ec" -type "float3" 0.59569973 0.59569973 0.59569973 ;
	setAttr ".cel[18].ep" 0.42741104960441589;
	setAttr ".cel[18].ec" -type "float3" 0.79426628 0.79426628 0.79426628 ;
	setAttr ".cel[19].ep" 0.43361425399780273;
	setAttr ".cel[19].ec" -type "float3" 0.5083304 0.5083304 0.5083304 ;
	setAttr ".cel[20].ep" 0.44875741004943848;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.52441203594207764;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.53893858194351196;
	setAttr ".cel[22].ec" -type "float3" 0.56312573 0.56312573 0.56312573 ;
	setAttr ".cel[23].ep" 0.54440963268280029;
	setAttr ".cel[23].ec" -type "float3" 0.75083429 0.75083429 0.75083429 ;
	setAttr ".cel[24].ep" 0.55082398653030396;
	setAttr ".cel[24].ec" -type "float3" 0.48053393 0.48053393 0.48053393 ;
	setAttr ".cel[25].ep" 0.56648248434066772;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.65783846378326416;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.67270958423614502;
	setAttr ".cel[27].ec" -type "float3" 0.63420427 0.63420427 0.63420427 ;
	setAttr ".cel[28].ep" 0.6783103346824646;
	setAttr ".cel[28].ec" -type "float3" 0.84560573 0.84560573 0.84560573 ;
	setAttr ".cel[29].ep" 0.68487685918807983;
	setAttr ".cel[29].ec" -type "float3" 0.54118764 0.54118764 0.54118764 ;
	setAttr ".cel[30].ep" 0.70090675354003906;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.79381698369979858;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.80452227592468262;
	setAttr ".cel[32].ec" -type "float3" 0.60154068 0.60154068 0.60154068 ;
	setAttr ".cel[33].ep" 0.80855417251586914;
	setAttr ".cel[33].ec" -type "float3" 0.80205423 0.80205423 0.80205423 ;
	setAttr ".cel[34].ep" 0.81328117847442627;
	setAttr ".cel[34].ec" -type "float3" 0.51331472 0.51331472 0.51331472 ;
	setAttr ".cel[35].ep" 0.82482057809829712;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.93939775228500366;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.9495580792427063;
	setAttr ".cel[37].ec" -type "float3" 0.62166929 0.62166929 0.62166929 ;
	setAttr ".cel[38].ep" 0.95338469743728638;
	setAttr ".cel[38].ec" -type "float3" 0.82889235 0.82889235 0.82889235 ;
	setAttr ".cel[39].ep" 0.95787107944488525;
	setAttr ".cel[39].ec" -type "float3" 0.53049111 0.53049111 0.53049111 ;
	setAttr ".cel[40].ep" 0.9688231348991394;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 1;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
createNode clamp -n "MaterialCaskFootArrestedLimit";
	rename -uid "FB0A1660-D648-A1C0-9C33-899D7139D174";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootArrested";
	rename -uid "7AD1D62F-994D-B0A9-C0FF-308BB2097B6B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.46000000834465027;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 1 1 1 ;
createNode multDL -n "MaterialCaskFootBrittle";
	rename -uid "5056A6A5-544E-9CAD-B829-5A9160979624";
createNode max -n "MaterialCaskFootBrittleLines";
	rename -uid "76FBC1B4-F249-4A5B-E419-29B1EB957971";
	setAttr -s 2 ".i";
	setAttr -s 2 ".i";
createNode clamp -n "MaterialCaskFootLipsLimit";
	rename -uid "0C1F483F-704B-5615-82BC-F99DB1041FBA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootLips";
	rename -uid "5FF44F6E-FE40-BDB0-A30E-E7B4D7A57535";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[1].ep" 0.16699999570846558;
	setAttr ".cel[1].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[2].ep" 0.31999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[3].ep" 0.56999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[4].ep" 0.94999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialCaskFootCore";
	rename -uid "89A9CD04-F14C-FE4B-52C5-26B3F4F26B18";
	setAttr -s 5 ".i1[4]"  0.17;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCaskFootCore0";
	rename -uid "1DAAF2BF-224A-C03C-DF0A-2CB8C6D642E0";
	setAttr ".i2" 0.54;
createNode multDL -n "MaterialCaskFootCore1";
	rename -uid "220FF27F-2E49-7BDF-B695-8588477A0D4F";
	setAttr ".i2" -0.5;
createNode multDL -n "MaterialCaskFootCore2";
	rename -uid "13DAC32D-B041-C1BE-CF06-A3B497416C0E";
	setAttr ".i2" 0.117;
createNode multDL -n "MaterialCaskFootCore3";
	rename -uid "14463AFE-6B40-DF56-76CC-F09044447D9E";
	setAttr ".i2" 0.084;
createNode plusMinusAverage -n "MaterialCaskFootUnseated";
	rename -uid "8034F849-0449-4A0E-EC42-B1B72DAE7DD3";
	setAttr -s 5 ".i1[4]"  0.51999998;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialCaskFootUnseated0";
	rename -uid "28CF4F8B-5F42-10A8-1A8D-32A0DF564A15";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialCaskFootUnseated1";
	rename -uid "053876E3-ED4E-3311-2DB1-4B97015717EE";
	setAttr ".i2" -0.59;
createNode multDL -n "MaterialCaskFootUnseated2";
	rename -uid "2FE34B07-544D-E668-DC19-378AC164E82F";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialCaskFootUnseated3";
	rename -uid "53BB0851-0E43-F795-31BD-7FB7AEE0195E";
	setAttr ".i2" 0.061;
createNode plusMinusAverage -n "MaterialCaskFootPoles";
	rename -uid "2E29056F-AD42-92F7-3948-9DA9842F1F25";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialCaskFootPoles0";
	rename -uid "E3BD6E0E-1345-26EE-799C-1EB6B1B66C23";
	setAttr ".i2" 0.41;
createNode multDL -n "MaterialCaskFootPoles1";
	rename -uid "2715F4B9-5347-7702-AACD-5E84A036AFCD";
	setAttr ".i2" 0.16;
createNode multDL -n "MaterialCaskFootPoles2";
	rename -uid "220B5CCA-E749-9E47-1533-33AC0A2D6F72";
	setAttr ".i2" 0.43;
createNode plusMinusAverage -n "MaterialCaskFootOldBoard";
	rename -uid "23F42286-F948-07EE-AF21-DF9BF7E6BB3F";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialCaskFootOldBoard0";
	rename -uid "D3FF2F45-1D4D-0ECF-6F9B-87BD9259DAAB";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialCaskFootFibres";
	rename -uid "43C7756D-4546-0221-6069-28B6CCC1C17A";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootFibres0";
	rename -uid "60301D9C-4244-0BC2-D660-D2B0D02EEEB8";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialCaskFootFibres1";
	rename -uid "1CDAED12-724C-01EC-8092-B19C50CF156A";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialCaskFootStainDifference";
	rename -uid "9FD4A6B7-2342-B2B6-215C-2CAD4B2F3C9A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootStainDifference0";
	rename -uid "BA4D0604-0443-9243-3063-838622ABEDE8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootStainDifference1";
	rename -uid "1F464473-924E-8B57-1564-DDA7069E7054";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCaskFootStainAmount";
	rename -uid "D49F5DD1-C743-8404-BFF3-0BA17157BB49";
createNode plusMinusAverage -n "MaterialCaskFootStain";
	rename -uid "ACFF3B41-E448-B98F-7E5C-8FA4B30038F2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootStain0";
	rename -uid "9DF5F793-9842-C5DE-660A-DFA80A6741C4";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootStain1";
	rename -uid "3A722B2B-CE43-13E4-893A-398FA14F2795";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCaskFootFibrousDamageDifference";
	rename -uid "915D7455-8F4D-7478-19EB-00ACC25B1E0A";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootFibrousDamageDifference0";
	rename -uid "0D4B64A6-7944-7B04-EAD1-A99A7B4D1BE5";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootFibrousDamageDifference1";
	rename -uid "9557D89D-1B42-32EE-63F5-62B15D02AE71";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCaskFootFibrousDamageAmount";
	rename -uid "07714DE8-C543-D1FC-4FD1-85BED901526F";
createNode plusMinusAverage -n "MaterialCaskFootFibrousDamage";
	rename -uid "F108C3CF-7142-1F16-E9B5-5F951A7A5FD3";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootFibrousDamage0";
	rename -uid "0613A162-984B-3F04-9A6D-27A030B2BB92";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootFibrousDamage1";
	rename -uid "E95179F0-F546-65AB-762F-388D2F56DC7A";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialCaskFootLossOfFinishDifference";
	rename -uid "088CEB9D-4841-AE82-2114-B39464153AC2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootLossOfFinishDifference0";
	rename -uid "ECB39BF1-1640-8B8E-7A09-63BD0B479DAB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootLossOfFinishDifference1";
	rename -uid "3B6D1E04-6246-7287-80FB-45983919864A";
	setAttr ".i2" -1;
createNode multDL -n "MaterialCaskFootLossOfFinishAmount";
	rename -uid "581EC8C0-E04A-5DD9-AAA7-C8B822FBBBCB";
createNode plusMinusAverage -n "MaterialCaskFootLossOfFinish";
	rename -uid "ECECF333-A64A-F041-EA7C-A4A91958A9E4";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialCaskFootLossOfFinish0";
	rename -uid "412A7B67-F74C-C9DA-F3C2-88918FD0EB8B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialCaskFootLossOfFinish1";
	rename -uid "A57D1FC7-8A46-4FBD-5617-1D9DB6F66D6C";
	setAttr ".i2" 1;
createNode clamp -n "MaterialCaskFootColourInputLimit";
	rename -uid "620A9292-9C41-1BF7-52B6-07BC391A5A37";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCaskFootReliefInputLimit";
	rename -uid "24800A21-5C4C-78EB-E9AE-B68263E7C42F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialCaskFootFinishInputLimit";
	rename -uid "E2DF1CB9-464B-C6EA-530E-6CA537EB498C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialCaskFootBody";
	rename -uid "449AA252-4148-910F-1A63-7A9171FAB145";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.0056053917 0.004024717 0.0033465358 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.02121901 0.013702083 0.0097212177 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.099898726 0.061246052 0.034339808 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.30946892 0.22322796 0.13013647 ;
createNode ramp -n "MaterialCaskFootFinish";
	rename -uid "4A308011-8944-EDD4-78C4-7F992E0DE2DD";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.52749997 0.52749997 0.52749997 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.315 0.315 0.315 ;
createNode ramp -n "MaterialCaskFootFieldSection";
	rename -uid "846E0240-BE40-44AA-C180-ECACF103D207";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialCaskFoot";
	rename -uid "781D7B98-404C-1162-F1B4-0298FAEDD393";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 13.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.383 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 33.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.131 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4500000476837158;
	setAttr ".specular_anisotropy" 0.28999999165534973;
	setAttr ".subsurface" 0.059999998658895493;
	setAttr ".subsurface_scale" 0.040000000000000008;
	setAttr ".coat" 0.075999997556209564;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [10.1, 13.9, 0.383], \"componentUuid\": \"000b22e1-51c6-5d88-bd41-403b93ae0c44\", \"composition\": \"Water-darkened elm and exposed fibre\", \"depthCm\": 0.383, \"digest\": \"3260dc53e09af57d3aa5de26155cb4e1a2c7cd98addbed6862b86f2b4bd82649\", \"domain\": \"surfaceHeight\", \"evidence\": \"Persistent damp at the bottom of a stave. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"Dark wet decay\", \"fineMm\": 0.131, \"finish\": \"Pressed damp splinters and dark checks\", \"heightCm\": 13.9, \"high\": 0.74, \"ior\": 1.45, \"key\": \"CaskFoot\", \"largeMm\": 33.8, \"layerUuid\": \"59f445dd-f5a1-5207-a3e5-1c04a4eeea0c\", \"liquid\": false, \"low\": 0.315, \"midMm\": 3.7, \"name\": \"Cask stave, spent outer foot\", \"objectUuid\": \"34570cca-6128-57bd-bb77-70d77ed08a8d\", \"offset\": 0.533, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Bottom outside of a discarded open stave on wet soil\", \"placementRules\": {\"opposite\": null, \"phase\": \"soft\", \"pores\": \"unresolved\", \"position\": [0.533, 0.042, 0.669, 0.478], \"profile\": {\"angle\": -5, \"count\": 7, \"cut\": 0.167, \"ends\": 8, \"warp\": 0.127}, \"seat\": \"387b8bc3-b4c9-5e5d-8f5c-5aa2f7e7ee11\", \"side\": 1, \"support\": {\"asset\": \"SoddenElm\", \"book\": \"Greens\", \"digest\": \"638e3643c8b792739bb2049f1f1bb53831b3e599de5272ec3c82a45d0cd11bda\", \"kind\": \"support\", \"uuid\": \"deb5edea-abf0-56cb-9e63-f7a2c04d499b\"}}, \"process\": \"study_fungus_split\", \"runs\": 7, \"settings\": {\"anisotropy\": 0.29, \"coat\": 0.076, \"subsurface\": 0.06, \"subsurfaceMm\": 0.4}, \"sources\": [\"https://www.spab.org.uk/advice/timber-decaying-fungi\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Breaks follow the grain from a split heel\", \"tones\": [\"110d0b\", \"281f19\", \"594634\", \"978265\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"13b2d7ea-eac8-5b03-beca-390ad521c4f3\", \"warpFraction\": 0.127, \"widthCm\": 10.1}");
createNode bump2d -n "MaterialCaskFootImpression";
	rename -uid "75B1A4D8-0E47-64FA-124E-EFBF645469A6";
	setAttr ".bd" 0.38299998641014099;
createNode shadingEngine -n "MaterialCaskFootCasting";
	rename -uid "A7526F17-5747-9FD7-07FD-BFBAAED38010";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "6CF6F296-D748-4560-5FFE-E0A318CC5F84";
createNode polyCube -n "polyCube4";
	rename -uid "B9CBEC3D-374B-E4CF-9611-52A4C7495330";
	setAttr ".w" 10.1;
	setAttr ".h" 2.222;
	setAttr ".d" 13.9;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel4";
	rename -uid "ECCBC54F-384B-AC29-711B-BABFBEE0840E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialCaskFootRead";
	rename -uid "8132DEBF-034F-D81E-8FE4-FDAB5EA00BE3";
	setAttr ".i1" -type "float3" 0.55203569 0.52096945 1 ;
createNode ramp -n "MaterialBleachedJoistBreadth";
	rename -uid "3EFDD01F-BB40-CA18-EF3C-C5A396D807D3";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBleachedJoistBreadthFrame";
	rename -uid "188E90B0-5045-45AD-3D5C-0A9842AC4EF1";
createNode ramp -n "MaterialBleachedJoistLength";
	rename -uid "B1622427-3946-1ADC-A7C2-4E95D6582A15";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBleachedJoistLengthFrame";
	rename -uid "CD797E07-8A47-DBCD-19F2-78B0E9F05B7A";
createNode noise -n "MaterialBleachedJoistColourCloud";
	rename -uid "8B3BACA1-9F4E-C716-5DF4-CB9504237AD5";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBleachedJoistColourCloudMatrix";
	rename -uid "0FA797B4-D944-A1EF-A26D-0488072F91FB";
	setAttr ".re" -type "float2" 3 5 ;
	setAttr ".of" -type "float2" 0.80578613 0.34188843 ;
createNode noise -n "MaterialBleachedJoistVelour";
	rename -uid "301E5873-C742-69FD-3F69-3FB54EC6A7BC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBleachedJoistVelourMatrix";
	rename -uid "86E0D42E-5349-C73B-36B7-C78C1A27E2E5";
	setAttr ".re" -type "float2" 34 39 ;
	setAttr ".of" -type "float2" 0.50772095 0.79335022 ;
createNode noise -n "MaterialBleachedJoistFinalTooth";
	rename -uid "BF91C044-824E-141A-EA57-8D9EEB5315AC";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBleachedJoistFinalToothMatrix";
	rename -uid "0971E543-ED46-206E-AAFF-F5B9D4B5A5A7";
	setAttr ".re" -type "float2" 703 1001 ;
	setAttr ".of" -type "float2" 0.32695007 0.18338013 ;
createNode noise -n "MaterialBleachedJoistWoodRuns";
	rename -uid "068E87B7-3B40-0884-F733-51A15DD33DF7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBleachedJoistWoodRunsMatrix";
	rename -uid "00D43808-CF4E-28E2-A516-18B9905CDB75";
	setAttr ".re" -type "float2" 88 9 ;
	setAttr ".of" -type "float2" 0.5962677 0.65019226 ;
	setAttr ".r" 3.0000000000000004;
createNode noise -n "MaterialBleachedJoistSkips";
	rename -uid "9704E129-6A44-A694-3B3E-7BAC3A22E2C1";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 10;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBleachedJoistSkipsMatrix";
	rename -uid "0FE2AC5C-324C-50DB-0D33-458F422FF537";
	setAttr ".re" -type "float2" 27 2 ;
	setAttr ".of" -type "float2" 0.59336853 0.49055481 ;
	setAttr ".r" 3.0000000000000004;
createNode noise -n "MaterialBleachedJoistKnotRotation";
	rename -uid "452D1445-3C4F-4AB2-8048-F29294ACCAB9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBleachedJoistKnotRotationMatrix";
	rename -uid "7D387EC4-7840-CF51-D1AC-FD80776EFB93";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.080245972 0.40620422 ;
createNode plusMinusAverage -n "MaterialBleachedJoistVerticalWander";
	rename -uid "1BDDBFA7-644E-A0AB-321C-B2A0CC535D8A";
	setAttr -s 4 ".i1[3]"  -0.06188;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBleachedJoistVerticalWander0";
	rename -uid "6CE95278-9344-4AD6-99E9-31AE69368209";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistVerticalWander1";
	rename -uid "1A487B6C-A34E-04CE-84BB-6EB37B0BA187";
	setAttr ".i2" 0.10948;
createNode multDL -n "MaterialBleachedJoistVerticalWander2";
	rename -uid "90D42C97-DA47-EE2D-25CA-278E5905C848";
	setAttr ".i2" 0.01428;
createNode plusMinusAverage -n "MaterialBleachedJoistCrossBreak";
	rename -uid "4CB6F5B1-1E43-D2CE-4ED9-D8B36CD90EAF";
	setAttr -s 4 ".i1[3]"  -0.040460002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBleachedJoistCrossBreak0";
	rename -uid "A276E0FC-4B44-8EF4-8C9F-AA977D81498C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistCrossBreak1";
	rename -uid "6F5871D4-4F47-808B-83DA-A2BDF922F507";
	setAttr ".i2" 0.07021;
createNode multDL -n "MaterialBleachedJoistCrossBreak2";
	rename -uid "0F9C56CE-3D4C-1ADA-404B-49A6C03B5FBF";
	setAttr ".i2" 0.010709999999999999;
createNode clamp -n "MaterialBleachedJoistEarlywoodLimit";
	rename -uid "10150858-0641-1C40-5DE1-7D8C7BE9AF17";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBleachedJoistEarlywood";
	rename -uid "2B89D453-3348-875B-07AC-64BE712D3A13";
	setAttr ".in" 2;
	setAttr -s 142 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.016398046165704727;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.021470917388796806;
	setAttr ".cel[2].ec" -type "float3" 0.59969151 0.59969151 0.59969151 ;
	setAttr ".cel[3].ep" 0.02338147908449173;
	setAttr ".cel[3].ec" -type "float3" 0.79958862 0.79958862 0.79958862 ;
	setAttr ".cel[4].ep" 0.025621449574828148;
	setAttr ".cel[4].ec" -type "float3" 0.51173675 0.51173675 0.51173675 ;
	setAttr ".cel[5].ep" 0.031089609488844872;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.042544141411781311;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.046571258455514908;
	setAttr ".cel[7].ec" -type "float3" 0.61475992 0.61475992 0.61475992 ;
	setAttr ".cel[8].ep" 0.048087965697050095;
	setAttr ".cel[8].ec" -type "float3" 0.81967986 0.81967986 0.81967986 ;
	setAttr ".cel[9].ep" 0.049866173416376114;
	setAttr ".cel[9].ec" -type "float3" 0.52459508 0.52459508 0.52459508 ;
	setAttr ".cel[10].ep" 0.05420709028840065;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.079752199351787567;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.08508666604757309;
	setAttr ".cel[12].ec" -type "float3" 0.60225928 0.60225928 0.60225928 ;
	setAttr ".cel[13].ep" 0.087095744907855988;
	setAttr ".cel[13].ec" -type "float3" 0.80301237 0.80301237 0.80301237 ;
	setAttr ".cel[14].ep" 0.089451223611831665;
	setAttr ".cel[14].ec" -type "float3" 0.51392794 0.51392794 0.51392794 ;
	setAttr ".cel[15].ep" 0.095201365649700165;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.12384466081857681;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.12842272222042084;
	setAttr ".cel[17].ec" -type "float3" 0.69177639 0.69177639 0.69177639 ;
	setAttr ".cel[18].ep" 0.13014693558216095;
	setAttr ".cel[18].ec" -type "float3" 0.92236853 0.92236853 0.92236853 ;
	setAttr ".cel[19].ep" 0.13216841220855713;
	setAttr ".cel[19].ec" -type "float3" 0.59031588 0.59031588 0.59031588 ;
	setAttr ".cel[20].ep" 0.13710321485996246;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.15874214470386505;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.16300132870674133;
	setAttr ".cel[22].ec" -type "float3" 0.5464769 0.5464769 0.5464769 ;
	setAttr ".cel[23].ep" 0.16460542380809784;
	setAttr ".cel[23].ec" -type "float3" 0.72863585 0.72863585 0.72863585 ;
	setAttr ".cel[24].ep" 0.16648609936237335;
	setAttr ".cel[24].ec" -type "float3" 0.46632695 0.46632695 0.46632695 ;
	setAttr ".cel[25].ep" 0.17107716202735901;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.18581314384937286;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.1899544894695282;
	setAttr ".cel[27].ec" -type "float3" 0.64674085 0.64674085 0.64674085 ;
	setAttr ".cel[28].ep" 0.19151420891284943;
	setAttr ".cel[28].ec" -type "float3" 0.86232108 0.86232108 0.86232108 ;
	setAttr ".cel[29].ep" 0.19334286451339722;
	setAttr ".cel[29].ec" -type "float3" 0.55188549 0.55188549 0.55188549 ;
	setAttr ".cel[30].ep" 0.19780690968036652;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.22532156109809875;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.22930330038070679;
	setAttr ".cel[32].ec" -type "float3" 0.65232784 0.65232784 0.65232784 ;
	setAttr ".cel[33].ep" 0.23080292344093323;
	setAttr ".cel[33].ec" -type "float3" 0.86977041 0.86977041 0.86977041 ;
	setAttr ".cel[34].ep" 0.23256109654903412;
	setAttr ".cel[34].ec" -type "float3" 0.55665308 0.55665308 0.55665308 ;
	setAttr ".cel[35].ep" 0.23685310781002045;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.2637401819229126;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.26737987995147705;
	setAttr ".cel[37].ec" -type "float3" 0.54928368 0.54928368 0.54928368 ;
	setAttr ".cel[38].ep" 0.26875066757202148;
	setAttr ".cel[38].ec" -type "float3" 0.7323783 0.7323783 0.7323783 ;
	setAttr ".cel[39].ep" 0.27035778760910034;
	setAttr ".cel[39].ec" -type "float3" 0.46872211 0.46872211 0.46872211 ;
	setAttr ".cel[40].ep" 0.27428111433982849;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.29335030913352966;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.29798465967178345;
	setAttr ".cel[42].ec" -type "float3" 0.61960751 0.61960751 0.61960751 ;
	setAttr ".cel[43].ep" 0.29973006248474121;
	setAttr ".cel[43].ec" -type "float3" 0.82614332 0.82614332 0.82614332 ;
	setAttr ".cel[44].ep" 0.30177637934684753;
	setAttr ".cel[44].ec" -type "float3" 0.5287317 0.5287317 0.5287317 ;
	setAttr ".cel[45].ep" 0.30677184462547302;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.32733544707298279;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.33237370848655701;
	setAttr ".cel[47].ec" -type "float3" 0.72182137 0.72182137 0.72182137 ;
	setAttr ".cel[48].ep" 0.33427122235298157;
	setAttr ".cel[48].ec" -type "float3" 0.96242851 0.96242851 0.96242851 ;
	setAttr ".cel[49].ep" 0.33649590611457825;
	setAttr ".cel[49].ec" -type "float3" 0.61595422 0.61595422 0.61595422 ;
	setAttr ".cel[50].ep" 0.34192678332328796;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.37378323078155518;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.3789115846157074;
	setAttr ".cel[52].ec" -type "float3" 0.67917693 0.67917693 0.67917693 ;
	setAttr ".cel[53].ep" 0.38084307312965393;
	setAttr ".cel[53].ec" -type "float3" 0.90556926 0.90556926 0.90556926 ;
	setAttr ".cel[54].ep" 0.38310754299163818;
	setAttr ".cel[54].ec" -type "float3" 0.57956433 0.57956433 0.57956433 ;
	setAttr ".cel[55].ep" 0.38863551616668701;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.40047153830528259;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.40429821610450745;
	setAttr ".cel[57].ec" -type "float3" 0.54096729 0.54096729 0.54096729 ;
	setAttr ".cel[58].ep" 0.405739426612854;
	setAttr ".cel[58].ec" -type "float3" 0.72128969 0.72128969 0.72128969 ;
	setAttr ".cel[59].ep" 0.40742912888526917;
	setAttr ".cel[59].ec" -type "float3" 0.4616254 0.4616254 0.4616254 ;
	setAttr ".cel[60].ep" 0.41155397891998291;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.43736350536346436;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.44306039810180664;
	setAttr ".cel[62].ec" -type "float3" 0.68090796 0.68090796 0.68090796 ;
	setAttr ".cel[63].ep" 0.44520595669746399;
	setAttr ".cel[63].ec" -type "float3" 0.90787733 0.90787733 0.90787733 ;
	setAttr ".cel[64].ep" 0.44772148132324219;
	setAttr ".cel[64].ec" -type "float3" 0.58104151 0.58104151 0.58104151 ;
	setAttr ".cel[65].ep" 0.45386224985122681;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.48010158538818359;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.48426476120948792;
	setAttr ".cel[67].ec" -type "float3" 0.6330896 0.6330896 0.6330896 ;
	setAttr ".cel[68].ep" 0.48583269119262695;
	setAttr ".cel[68].ec" -type "float3" 0.84411949 0.84411949 0.84411949 ;
	setAttr ".cel[69].ep" 0.48767098784446716;
	setAttr ".cel[69].ec" -type "float3" 0.54023647 0.54023647 0.54023647 ;
	setAttr ".cel[70].ep" 0.49215856194496155;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.5113825798034668;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.51601558923721313;
	setAttr ".cel[72].ec" -type "float3" 0.61264288 0.61264288 0.61264288 ;
	setAttr ".cel[73].ep" 0.51776045560836792;
	setAttr ".cel[73].ec" -type "float3" 0.81685722 0.81685722 0.81685722 ;
	setAttr ".cel[74].ep" 0.5198061466217041;
	setAttr ".cel[74].ec" -type "float3" 0.52278858 0.52278858 0.52278858 ;
	setAttr ".cel[75].ep" 0.52480012178421021;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.54509246349334717;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.55061715841293335;
	setAttr ".cel[77].ec" -type "float3" 0.60339367 0.60339367 0.60339367 ;
	setAttr ".cel[78].ep" 0.55269789695739746;
	setAttr ".cel[78].ec" -type "float3" 0.80452496 0.80452496 0.80452496 ;
	setAttr ".cel[79].ep" 0.55513733625411987;
	setAttr ".cel[79].ec" -type "float3" 0.51489598 0.51489598 0.51489598 ;
	setAttr ".cel[80].ep" 0.5610925555229187;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.58088523149490356;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.58482515811920166;
	setAttr ".cel[82].ec" -type "float3" 0.61948103 0.61948103 0.61948103 ;
	setAttr ".cel[83].ep" 0.58630901575088501;
	setAttr ".cel[83].ec" -type "float3" 0.8259747 0.8259747 0.8259747 ;
	setAttr ".cel[84].ep" 0.58804869651794434;
	setAttr ".cel[84].ec" -type "float3" 0.52862382 0.52862382 0.52862382 ;
	setAttr ".cel[85].ep" 0.59229558706283569;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.61726385354995728;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.62256240844726562;
	setAttr ".cel[87].ec" -type "float3" 0.5815981 0.5815981 0.5815981 ;
	setAttr ".cel[88].ep" 0.6245579719543457;
	setAttr ".cel[88].ec" -type "float3" 0.77546412 0.77546412 0.77546412 ;
	setAttr ".cel[89].ep" 0.62689763307571411;
	setAttr ".cel[89].ec" -type "float3" 0.49629706 0.49629706 0.49629706 ;
	setAttr ".cel[90].ep" 0.63260906934738159;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.65398770570755005;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.65762835741043091;
	setAttr ".cel[92].ec" -type "float3" 0.65873748 0.65873748 0.65873748 ;
	setAttr ".cel[93].ep" 0.65899950265884399;
	setAttr ".cel[93].ec" -type "float3" 0.87831664 0.87831664 0.87831664 ;
	setAttr ".cel[94].ep" 0.66060703992843628;
	setAttr ".cel[94].ec" -type "float3" 0.56212264 0.56212264 0.56212264 ;
	setAttr ".cel[95].ep" 0.66453135013580322;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.68899697065353394;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.69474190473556519;
	setAttr ".cel[97].ec" -type "float3" 0.52532136 0.52532136 0.52532136 ;
	setAttr ".cel[98].ep" 0.69690555334091187;
	setAttr ".cel[98].ec" -type "float3" 0.70042849 0.70042849 0.70042849 ;
	setAttr ".cel[99].ep" 0.69944226741790771;
	setAttr ".cel[99].ec" -type "float3" 0.44827425 0.44827425 0.44827425 ;
	setAttr ".cel[100].ep" 0.70563489198684692;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.73078423738479614;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.73473542928695679;
	setAttr ".cel[102].ec" -type "float3" 0.70470494 0.70470494 0.70470494 ;
	setAttr ".cel[103].ep" 0.73622357845306396;
	setAttr ".cel[103].ec" -type "float3" 0.93960661 0.93960661 0.93960661 ;
	setAttr ".cel[104].ep" 0.73796826601028442;
	setAttr ".cel[104].ec" -type "float3" 0.60134822 0.60134822 0.60134822 ;
	setAttr ".cel[105].ep" 0.74222737550735474;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.75773090124130249;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.7623676061630249;
	setAttr ".cel[107].ec" -type "float3" 0.53241837 0.53241837 0.53241837 ;
	setAttr ".cel[108].ep" 0.76411384344100952;
	setAttr ".cel[108].ec" -type "float3" 0.70989114 0.70989114 0.70989114 ;
	setAttr ".cel[109].ep" 0.76616120338439941;
	setAttr ".cel[109].ec" -type "float3" 0.45433035 0.45433035 0.45433035 ;
	setAttr ".cel[110].ep" 0.77115923166275024;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.79609328508377075;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.80009657144546509;
	setAttr ".cel[112].ec" -type "float3" 0.60670149 0.60670149 0.60670149 ;
	setAttr ".cel[113].ep" 0.80160427093505859;
	setAttr ".cel[113].ec" -type "float3" 0.80893534 0.80893534 0.80893534 ;
	setAttr ".cel[114].ep" 0.80337196588516235;
	setAttr ".cel[114].ec" -type "float3" 0.51771861 0.51771861 0.51771861 ;
	setAttr ".cel[115].ep" 0.80768722295761108;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.83701705932617188;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.84241116046905518;
	setAttr ".cel[117].ec" -type "float3" 0.60258305 0.60258305 0.60258305 ;
	setAttr ".cel[118].ep" 0.84444266557693481;
	setAttr ".cel[118].ec" -type "float3" 0.80344409 0.80344409 0.80344409 ;
	setAttr ".cel[119].ep" 0.84682446718215942;
	setAttr ".cel[119].ec" -type "float3" 0.5142042 0.5142042 0.5142042 ;
	setAttr ".cel[120].ep" 0.85263890027999878;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.87040168046951294;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.87389737367630005;
	setAttr ".cel[122].ec" -type "float3" 0.53015614 0.53015614 0.53015614 ;
	setAttr ".cel[123].ep" 0.87521392107009888;
	setAttr ".cel[123].ec" -type "float3" 0.70687479 0.70687479 0.70687479 ;
	setAttr ".cel[124].ep" 0.87675744295120239;
	setAttr ".cel[124].ec" -type "float3" 0.45239988 0.45239988 0.45239988 ;
	setAttr ".cel[125].ep" 0.88052552938461304;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.9031752347946167;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.90886515378952026;
	setAttr ".cel[127].ec" -type "float3" 0.57395899 0.57395899 0.57395899 ;
	setAttr ".cel[128].ep" 0.91100811958312988;
	setAttr ".cel[128].ec" -type "float3" 0.7652787 0.7652787 0.7652787 ;
	setAttr ".cel[129].ep" 0.91352057456970215;
	setAttr ".cel[129].ec" -type "float3" 0.48977834 0.48977834 0.48977834 ;
	setAttr ".cel[130].ep" 0.91965389251708984;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.94103193283081055;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.94444853067398071;
	setAttr ".cel[132].ec" -type "float3" 0.68688917 0.68688917 0.68688917 ;
	setAttr ".cel[133].ep" 0.94573527574539185;
	setAttr ".cel[133].ec" -type "float3" 0.91585219 0.91585219 0.91585219 ;
	setAttr ".cel[134].ep" 0.94724386930465698;
	setAttr ".cel[134].ec" -type "float3" 0.5861454 0.5861454 0.5861454 ;
	setAttr ".cel[135].ep" 0.95092666149139404;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.97942960262298584;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.98527055978775024;
	setAttr ".cel[137].ec" -type "float3" 0.70035136 0.70035136 0.70035136 ;
	setAttr ".cel[138].ep" 0.98747038841247559;
	setAttr ".cel[138].ec" -type "float3" 0.93380177 0.93380177 0.93380177 ;
	setAttr ".cel[139].ep" 0.99004948139190674;
	setAttr ".cel[139].ec" -type "float3" 0.59763312 0.59763312 0.59763312 ;
	setAttr ".cel[140].ep" 0.99634552001953125;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 1;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialBleachedJoistSoftPatchX";
	rename -uid "22567941-7845-0D8A-5B20-BFB1B93BF7B7";
	setAttr -s 3 ".i1[2]"  -1.84207749;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistSoftPatchX0";
	rename -uid "C1B58394-3348-DF14-2539-46B0940468B5";
	setAttr ".i2" 2.0804781974053621;
createNode multDL -n "MaterialBleachedJoistSoftPatchX1";
	rename -uid "7B09E66F-3947-5F4B-2EB0-35BCBA479BF0";
	setAttr ".i2" 0.10903324217279964;
createNode plusMinusAverage -n "MaterialBleachedJoistSoftPatchY";
	rename -uid "1F69523D-C94B-195C-FDC3-87A75D920B1F";
	setAttr -s 3 ".i1[2]"  -1.064296961;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistSoftPatchY0";
	rename -uid "68E8EF84-2A4C-9B4C-C9C9-1F8FF07A7741";
	setAttr ".i2" -0.078819211209252754;
createNode multDL -n "MaterialBleachedJoistSoftPatchY1";
	rename -uid "03F6652A-FB4C-D730-CE56-DC8C1319EB47";
	setAttr ".i2" 1.5039601427026714;
createNode multDL -n "MaterialBleachedJoistSoftPatchUU";
	rename -uid "0CB85A34-CF4F-5AFE-25BE-DDAC8E661479";
createNode multDL -n "MaterialBleachedJoistSoftPatchVV";
	rename -uid "216362AA-D547-B4DF-A91C-F3A2C82F47B9";
createNode plusMinusAverage -n "MaterialBleachedJoistSoftPatchRadius";
	rename -uid "E9783D94-A045-8321-DB69-48BBEFB39BA5";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistSoftPatchRadius0";
	rename -uid "A170DDD6-4F43-4D7E-35E4-10840DF95F93";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistSoftPatchRadius1";
	rename -uid "C14DE2D9-0C47-41F5-4AFD-1AB0D3440275";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBleachedJoistBoundary";
	rename -uid "439D6797-C54F-878C-F6D1-23B1B6188022";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBleachedJoistBoundary0";
	rename -uid "E0CD2CCD-C241-98F8-C3F0-40A2020925C7";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialBleachedJoistBoundary1";
	rename -uid "6B9E313E-CC49-2F76-3E30-A4A7F50BC24B";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialBleachedJoistBoundary2";
	rename -uid "6B15088E-154F-5CFD-D61C-239E5CF8F199";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialBleachedJoistDisintegratedLimit";
	rename -uid "050FF66B-1F43-DA65-24B6-B380623D0190";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBleachedJoistDisintegrated";
	rename -uid "DA908C52-EA46-978D-B435-238688F0E1E3";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialBleachedJoistCarpentry";
	rename -uid "457C0F8F-A349-B068-D37D-8F87F5A580E8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBleachedJoistCarpentry0";
	rename -uid "BAE7529E-B648-4D5D-144D-EAA2A9F632F6";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialBleachedJoistCarpentry1";
	rename -uid "31C56B51-484C-3625-2A40-A4ACBC28052A";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialBleachedJoistCarpentry2";
	rename -uid "C4823D11-084B-E7BE-88C2-C0852AC8706B";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialBleachedJoistCarpentry3";
	rename -uid "40965D2F-6F47-24D4-04D7-EAADD4DCDBB9";
	setAttr ".i2" 0.17;
createNode noise -n "MaterialBleachedJoistLongBundles";
	rename -uid "88C8E088-344B-D43A-E29F-45B8E8BF848D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 2;
	setAttr ".d" 0.54000002145767212;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBleachedJoistLongBundlesMatrix";
	rename -uid "E8CFAC90-3841-DE38-C92A-9FA18B2860AA";
	setAttr ".re" -type "float2" 41 6 ;
	setAttr ".of" -type "float2" 0.28240967 0.49264526 ;
	setAttr ".r" 3.0000000000000004;
createNode clamp -n "MaterialBleachedJoistPithLimit";
	rename -uid "7E27A2EA-5742-DFF3-AD81-7780F288EFEC";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBleachedJoistPith";
	rename -uid "D106E3EA-7A4A-6F91-CFE2-A8B495D28BC5";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[3].ep" 0.37999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.99000001 0.99000001 0.99000001 ;
createNode plusMinusAverage -n "MaterialBleachedJoistPale";
	rename -uid "54EBE546-9C45-339E-41B7-EDB20B350F10";
	setAttr -s 5 ".i1[4]"  0.25;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBleachedJoistPale0";
	rename -uid "1EA3C50E-554B-0B4C-2BF7-E2B07C266E1D";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialBleachedJoistPale1";
	rename -uid "647B0C5A-624C-54E6-F3CC-A799BFB402DE";
	setAttr ".i2" 0.43;
createNode multDL -n "MaterialBleachedJoistPale2";
	rename -uid "57A41E76-2145-8864-88CE-B198530A34BC";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialBleachedJoistPale3";
	rename -uid "B9376ADC-BE42-A1B4-2192-468DE259E9F6";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialBleachedJoistRaised";
	rename -uid "1FDB36E7-5F4E-88AA-3D98-D982E148C6FB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBleachedJoistRaised0";
	rename -uid "D3FC104E-0747-D0D3-F487-0991B51EA7E0";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialBleachedJoistRaised1";
	rename -uid "14E5FE20-EA4D-4AB8-95C4-6A9D690CC7BB";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialBleachedJoistRaised2";
	rename -uid "968A630A-EA43-F5DE-A092-7C80D02B2D46";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialBleachedJoistRaised3";
	rename -uid "3C2FD174-374B-3391-047C-22B8A103D913";
	setAttr ".i2" 0.05;
createNode plusMinusAverage -n "MaterialBleachedJoistMatting";
	rename -uid "6800B700-434C-B7EC-E0A0-268798AAEFD9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBleachedJoistMatting0";
	rename -uid "520CF7EF-624F-FE3A-CF42-EEA16560C244";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialBleachedJoistMatting1";
	rename -uid "31AFE385-E641-F2BE-FDCD-43A97BD5949F";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialBleachedJoistMatting2";
	rename -uid "FFCF5304-F943-ECDE-9BFD-9C8616CB3F93";
	setAttr ".i2" 0.31;
createNode plusMinusAverage -n "MaterialBleachedJoistOldBoard";
	rename -uid "36D2223D-F040-CEF7-7FE2-7BA07E4B9BFE";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialBleachedJoistOldBoard0";
	rename -uid "675A9293-E34B-5D21-D4FA-59892CB8E549";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialBleachedJoistFibres";
	rename -uid "5F00CD4F-1643-D5E8-CACD-C38EE2DB4A1A";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistFibres0";
	rename -uid "F45A77D8-954F-4381-EA49-6D95DF9F98B4";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialBleachedJoistFibres1";
	rename -uid "405B6BE1-8142-EF1E-9FA2-509B06DC0F1D";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialBleachedJoistStainDifference";
	rename -uid "AC33AA31-5541-95CE-A75B-F482E4CEDF0C";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistStainDifference0";
	rename -uid "8FDA65B9-8842-00C5-765D-3EAB34690A46";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistStainDifference1";
	rename -uid "02DF2F6F-2947-77A0-B5FF-C891404EA051";
	setAttr ".i2" -1;
createNode multDL -n "MaterialBleachedJoistStainAmount";
	rename -uid "65A0C512-E24C-615D-885C-42B0E6FBAB7D";
createNode plusMinusAverage -n "MaterialBleachedJoistStain";
	rename -uid "B59697B8-324A-2AC5-B7F7-A7A2E784A091";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistStain0";
	rename -uid "C743FEC4-5C46-8A14-5E5F-17993FADF51A";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistStain1";
	rename -uid "53F3EF08-E849-5B7C-D08F-24926CC01FFB";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBleachedJoistFibrousDamageDifference";
	rename -uid "1DF0C1D7-F147-BACC-5431-728323652E36";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistFibrousDamageDifference0";
	rename -uid "885544DC-844D-CF3E-9D72-21BB8318132D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistFibrousDamageDifference1";
	rename -uid "C78086B5-A145-F260-97CD-878F3DB9646B";
	setAttr ".i2" -1;
createNode multDL -n "MaterialBleachedJoistFibrousDamageAmount";
	rename -uid "81F6D244-8644-06A0-303A-76A7E2628845";
createNode plusMinusAverage -n "MaterialBleachedJoistFibrousDamage";
	rename -uid "3E65CF19-BF46-AD94-9C5E-21A1A5F52AE4";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistFibrousDamage0";
	rename -uid "B066F67E-DD40-B4BE-7D23-9A9AA0FDCBC6";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistFibrousDamage1";
	rename -uid "B233AB0A-614C-1793-AC13-74B3C5E5D21F";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBleachedJoistLossOfFinishDifference";
	rename -uid "0547B7E8-D340-CE32-27A4-D287CB28D825";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistLossOfFinishDifference0";
	rename -uid "A6607DC0-A346-A1EE-9E47-19A1F77F29BA";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistLossOfFinishDifference1";
	rename -uid "5C07D35F-284D-3D8F-4BBD-D5A3C1DB38E9";
	setAttr ".i2" -1;
createNode multDL -n "MaterialBleachedJoistLossOfFinishAmount";
	rename -uid "C65CE069-7344-AA6F-5145-1E95A383C1BE";
createNode plusMinusAverage -n "MaterialBleachedJoistLossOfFinish";
	rename -uid "79F79F89-0047-4C56-0263-36BA93FA5A75";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBleachedJoistLossOfFinish0";
	rename -uid "B3464EB5-7247-8F7B-C4B8-0E922F2D9FFC";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBleachedJoistLossOfFinish1";
	rename -uid "2772AA28-EA4B-D4CD-6B9B-A5A62D4471D5";
	setAttr ".i2" 1;
createNode clamp -n "MaterialBleachedJoistColourInputLimit";
	rename -uid "33EC7306-BD4E-4420-BE65-1CAA0F09EA24";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBleachedJoistReliefInputLimit";
	rename -uid "8527609C-3946-1299-B461-D3A5B4315489";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBleachedJoistFinishInputLimit";
	rename -uid "88E18011-C84B-8561-4A2D-5FBC6E293B1E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBleachedJoistBody";
	rename -uid "09083D2D-724F-329C-45B9-E280F03A22E4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.036889449 0.01850022 0.011612245 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.23074006 0.14126329 0.064803265 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.55201143 0.41254261 0.21223076 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.77582222 0.66538727 0.43415365 ;
createNode ramp -n "MaterialBleachedJoistFinish";
	rename -uid "183E462D-1A43-F529-7B86-3AA861639958";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.69499999 0.69499999 0.69499999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.5 0.5 0.5 ;
createNode ramp -n "MaterialBleachedJoistFieldSection";
	rename -uid "9D45D526-1841-4FA3-0A5F-E7BB92253038";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBleachedJoist";
	rename -uid "A0957C4D-F74A-11F9-58B7-D69F5EE66915";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 10.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16.6 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.395 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 29.9 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.1 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.148 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4780000448226929;
	setAttr ".specular_anisotropy" 0.31799998879432678;
	setAttr ".subsurface" 0.18999999761581421;
	setAttr ".subsurface_scale" 0.074;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [10.4, 16.6, 0.395], \"componentUuid\": \"460ef565-adb6-560a-8d7c-82773f039c04\", \"composition\": \"Elm bundles with a pale, ragged worn face\", \"depthCm\": 0.395, \"digest\": \"3041394ebf34659793fd41cf703adf57246820a45369ba3a085a52ad4c7ef332\", \"domain\": \"surfaceHeight\", \"evidence\": \"Loss of darker material leaves pale fibres. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"White timber loss\", \"fineMm\": 0.148, \"finish\": \"Soft cream filaments with darker remaining grain\", \"heightCm\": 16.6, \"high\": 0.89, \"ior\": 1.478, \"key\": \"BleachedJoist\", \"largeMm\": 29.9, \"layerUuid\": \"e4b2a5fd-20a1-51bb-bc87-e367b32fd834\", \"liquid\": false, \"low\": 0.5, \"midMm\": 3.1, \"name\": \"Bleached hardwood, split joist edge\", \"objectUuid\": \"b5246663-48be-5339-bbe7-0d88d80e9507\", \"offset\": 0.846, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Return edge of a broken floor above a damp vault\", \"placementRules\": {\"opposite\": null, \"phase\": \"fibrous\", \"pores\": \"unresolved\", \"position\": [0.846, 0.752, 0.48, 0.664], \"profile\": {\"angle\": 3, \"count\": 14, \"warp\": 0.119}, \"seat\": \"e8219163-6153-5778-9519-7f55fb3f59ac\", \"side\": 1, \"support\": {\"asset\": \"ElmPlanks\", \"book\": \"Joiner\", \"digest\": \"daaee53461f65bc20b235b21f53ebcffa38f0ac9cc74ed764693eeddc79967e4\", \"kind\": \"support\", \"uuid\": \"02c4e037-e248-5515-aa85-6e89674bc145\"}}, \"process\": \"study_fungus_strands\", \"runs\": 14, \"settings\": {\"anisotropy\": 0.318, \"coat\": 0.01, \"subsurface\": 0.19, \"subsurfaceMm\": 0.74}, \"sources\": [\"https://www.spab.org.uk/advice/timber-decaying-fungi\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Uneven longitudinal separation\", \"tones\": [\"36251c\", \"846948\", \"c4ac7f\", \"e4d5b0\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"f168f6cf-ff9b-5820-8a04-cfac6ca6d5fe\", \"warpFraction\": 0.119, \"widthCm\": 10.4}");
createNode bump2d -n "MaterialBleachedJoistImpression";
	rename -uid "5B7C6C12-A14F-0E9F-8D29-EAA323D74BFF";
	setAttr ".bd" 0.39500001072883606;
createNode shadingEngine -n "MaterialBleachedJoistCasting";
	rename -uid "9E3E5D80-FC4C-9087-D2B2-69B74D7F4E4E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "1D5913FF-674E-7C74-AED5-41B955233A8F";
createNode polyCube -n "polyCube5";
	rename -uid "B1C1F0CA-E44D-C238-487A-BEA34683BB1D";
	setAttr ".w" 10.4;
	setAttr ".h" 2.2880000000000003;
	setAttr ".d" 16.6;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel5";
	rename -uid "EA8CC63F-0148-76E6-56DC-669DF1572E0B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBleachedJoistRead";
	rename -uid "D5141AF6-EE4C-6321-73A8-D8BF45C4CD78";
	setAttr ".i1" -type "float3" 0.55633175 0.69434637 1 ;
createNode ramp -n "MaterialPaleBeechBreadth";
	rename -uid "D3FD43CC-E240-676D-45D8-C181CAE9A4BD";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPaleBeechBreadthFrame";
	rename -uid "89854229-3E44-0C0F-891B-C69E4D137AC1";
createNode ramp -n "MaterialPaleBeechLength";
	rename -uid "D8DF1258-9E44-1E9C-B36C-B0BDC65A3847";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialPaleBeechLengthFrame";
	rename -uid "03D4808D-904B-5784-FB35-93A02BB39D82";
createNode noise -n "MaterialPaleBeechColourCloud";
	rename -uid "05A0A515-CE4D-67F0-761B-348CE1093A37";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPaleBeechColourCloudMatrix";
	rename -uid "4E9D23E6-AC45-8ED2-3FB8-0191329C9951";
	setAttr ".re" -type "float2" 4 5 ;
	setAttr ".of" -type "float2" 0.60482788 0.63702393 ;
createNode noise -n "MaterialPaleBeechVelour";
	rename -uid "72CD49C7-8641-6FEA-33A0-128738B212DB";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPaleBeechVelourMatrix";
	rename -uid "F14E49C3-C34D-3B90-8F17-A48663B320A2";
	setAttr ".re" -type "float2" 21 23 ;
	setAttr ".of" -type "float2" 0.74212646 0.35058594 ;
createNode noise -n "MaterialPaleBeechFinalTooth";
	rename -uid "EC1638F7-2744-07DE-0918-309E661807C2";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPaleBeechFinalToothMatrix";
	rename -uid "5953B40E-E045-AB80-DE7A-4992E206A0B1";
	setAttr ".re" -type "float2" 707 936 ;
	setAttr ".of" -type "float2" 0.6118927 0.40653992 ;
createNode noise -n "MaterialPaleBeechWoodRuns";
	rename -uid "656E14B1-5644-191C-8F0B-DA9B41F980AE";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 5;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPaleBeechWoodRunsMatrix";
	rename -uid "EA203FFF-994E-0284-418B-D7ADFD0D1E75";
	setAttr ".re" -type "float2" 11 1 ;
	setAttr ".of" -type "float2" 0.8183136 0.87216187 ;
	setAttr ".r" -8;
createNode noise -n "MaterialPaleBeechSkips";
	rename -uid "E6C90B83-FB48-8E5B-CBD9-8F8B8B5601BA";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPaleBeechSkipsMatrix";
	rename -uid "90A6EB6B-4348-FCCB-DD53-508F8FA221C2";
	setAttr ".re" -type "float2" 272 19 ;
	setAttr ".of" -type "float2" 0.039718628 0.46153259 ;
	setAttr ".r" -8;
createNode noise -n "MaterialPaleBeechKnotRotation";
	rename -uid "39D2E7DC-5E49-78FB-1773-2199CF2163E7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialPaleBeechKnotRotationMatrix";
	rename -uid "2F299160-5349-C3B7-7E90-8FA417935DF7";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.22113037 0.44039917 ;
createNode plusMinusAverage -n "MaterialPaleBeechVerticalWander";
	rename -uid "EE922C79-074E-1F5E-F55D-A3BCB74FDDFC";
	setAttr -s 4 ".i1[3]"  -0.037439998;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleBeechVerticalWander0";
	rename -uid "8AEDA504-8B4F-15F6-2EAA-CA925025D6E1";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechVerticalWander1";
	rename -uid "5ACDF449-DD49-0CEC-E331-E0A257382A48";
	setAttr ".i2" 0.06624;
createNode multDL -n "MaterialPaleBeechVerticalWander2";
	rename -uid "21D8155F-2F4B-BC4C-7768-B88C62274A4D";
	setAttr ".i2" 0.0086399999999999984;
createNode plusMinusAverage -n "MaterialPaleBeechCrossBreak";
	rename -uid "E9D15284-C346-DAC2-C68B-A3878CBCFCAF";
	setAttr -s 4 ".i1[3]"  -0.02448;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleBeechCrossBreak0";
	rename -uid "043C6CE7-E24C-3C38-58F3-73AE5372FC5D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechCrossBreak1";
	rename -uid "0C73F3EE-0A4B-E473-9C36-9EB160B52573";
	setAttr ".i2" 0.04248;
createNode multDL -n "MaterialPaleBeechCrossBreak2";
	rename -uid "858929DA-674E-68C3-9841-769D4F703726";
	setAttr ".i2" 0.00648;
createNode clamp -n "MaterialPaleBeechEarlywoodLimit";
	rename -uid "B269FC5B-E948-C893-A51A-359873CC0549";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPaleBeechEarlywood";
	rename -uid "90E89BCD-3641-9B09-FA56-239EA8B04FEC";
	setAttr ".in" 2;
	setAttr -s 92 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.014724148437380791;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.023171707987785339;
	setAttr ".cel[2].ec" -type "float3" 0.576038 0.576038 0.576038 ;
	setAttr ".cel[3].ep" 0.026353256776928902;
	setAttr ".cel[3].ec" -type "float3" 0.76805073 0.76805073 0.76805073 ;
	setAttr ".cel[4].ep" 0.030083347111940384;
	setAttr ".cel[4].ec" -type "float3" 0.49155244 0.49155244 0.49155244 ;
	setAttr ".cel[5].ep" 0.039189159870147705;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.078504540026187897;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.084203615784645081;
	setAttr ".cel[7].ec" -type "float3" 0.51871854 0.51871854 0.51871854 ;
	setAttr ".cel[8].ep" 0.086350016295909882;
	setAttr ".cel[8].ec" -type "float3" 0.6916247 0.6916247 0.6916247 ;
	setAttr ".cel[9].ep" 0.088866494596004486;
	setAttr ".cel[9].ec" -type "float3" 0.4426398 0.4426398 0.4426398 ;
	setAttr ".cel[10].ep" 0.095009647309780121;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.12364476919174194;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.13058052957057953;
	setAttr ".cel[12].ec" -type "float3" 0.63964325 0.63964325 0.63964325 ;
	setAttr ".cel[13].ep" 0.13319268822669983;
	setAttr ".cel[13].ec" -type "float3" 0.85285765 0.85285765 0.85285765 ;
	setAttr ".cel[14].ep" 0.13625523447990417;
	setAttr ".cel[14].ec" -type "float3" 0.54582888 0.54582888 0.54582888 ;
	setAttr ".cel[15].ep" 0.14373144507408142;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.17721924185752869;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.18373203277587891;
	setAttr ".cel[17].ec" -type "float3" 0.65184772 0.65184772 0.65184772 ;
	setAttr ".cel[18].ep" 0.18618489801883698;
	setAttr ".cel[18].ec" -type "float3" 0.86913031 0.86913031 0.86913031 ;
	setAttr ".cel[19].ep" 0.18906067311763763;
	setAttr ".cel[19].ec" -type "float3" 0.55624342 0.55624342 0.55624342 ;
	setAttr ".cel[20].ep" 0.19608095288276672;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.24532479047775269;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.25160995125770569;
	setAttr ".cel[22].ec" -type "float3" 0.53802192 0.53802192 0.53802192 ;
	setAttr ".cel[23].ep" 0.25397706031799316;
	setAttr ".cel[23].ec" -type "float3" 0.71736258 0.71736258 0.71736258 ;
	setAttr ".cel[24].ep" 0.25675234198570251;
	setAttr ".cel[24].ec" -type "float3" 0.45911205 0.45911205 0.45911205 ;
	setAttr ".cel[25].ep" 0.26352724432945251;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.29961201548576355;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.30792388319969177;
	setAttr ".cel[27].ec" -type "float3" 0.63481575 0.63481575 0.63481575 ;
	setAttr ".cel[28].ep" 0.31105434894561768;
	setAttr ".cel[28].ec" -type "float3" 0.846421 0.846421 0.846421 ;
	setAttr ".cel[29].ep" 0.31472453474998474;
	setAttr ".cel[29].ec" -type "float3" 0.54170942 0.54170942 0.54170942 ;
	setAttr ".cel[30].ep" 0.32368409633636475;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.35060453414916992;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.356732577085495;
	setAttr ".cel[32].ec" -type "float3" 0.59706992 0.59706992 0.59706992 ;
	setAttr ".cel[33].ep" 0.35904055833816528;
	setAttr ".cel[33].ec" -type "float3" 0.79609323 0.79609323 0.79609323 ;
	setAttr ".cel[34].ep" 0.36174646019935608;
	setAttr ".cel[34].ec" -type "float3" 0.50949967 0.50949967 0.50949967 ;
	setAttr ".cel[35].ep" 0.36835202574729919;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.403982013463974;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.41222605109214783;
	setAttr ".cel[37].ec" -type "float3" 0.66355664 0.66355664 0.66355664 ;
	setAttr ".cel[38].ep" 0.41533094644546509;
	setAttr ".cel[38].ec" -type "float3" 0.88474214 0.88474214 0.88474214 ;
	setAttr ".cel[39].ep" 0.41897115111351013;
	setAttr ".cel[39].ec" -type "float3" 0.56623501 0.56623501 0.56623501 ;
	setAttr ".cel[40].ep" 0.42785760760307312;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.45361930131912231;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.46247455477714539;
	setAttr ".cel[42].ec" -type "float3" 0.5572204 0.5572204 0.5572204 ;
	setAttr ".cel[43].ep" 0.46580964326858521;
	setAttr ".cel[43].ec" -type "float3" 0.74296051 0.74296051 0.74296051 ;
	setAttr ".cel[44].ep" 0.46971973776817322;
	setAttr ".cel[44].ec" -type "float3" 0.47549474 0.47549474 0.47549474 ;
	setAttr ".cel[45].ep" 0.47926497459411621;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.52099859714508057;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.52984237670898438;
	setAttr ".cel[47].ec" -type "float3" 0.55514669 0.55514669 0.55514669 ;
	setAttr ".cel[48].ep" 0.53317314386367798;
	setAttr ".cel[48].ec" -type "float3" 0.74019563 0.74019563 0.74019563 ;
	setAttr ".cel[49].ep" 0.53707820177078247;
	setAttr ".cel[49].ec" -type "float3" 0.4737252 0.4737252 0.4737252 ;
	setAttr ".cel[50].ep" 0.54661113023757935;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.56957405805587769;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.57743918895721436;
	setAttr ".cel[52].ec" -type "float3" 0.63489759 0.63489759 0.63489759 ;
	setAttr ".cel[53].ep" 0.58040136098861694;
	setAttr ".cel[53].ec" -type "float3" 0.84653014 0.84653014 0.84653014 ;
	setAttr ".cel[54].ep" 0.58387428522109985;
	setAttr ".cel[54].ec" -type "float3" 0.54177928 0.54177928 0.54177928 ;
	setAttr ".cel[55].ep" 0.59235227108001709;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.6345517635345459;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.64043611288070679;
	setAttr ".cel[57].ec" -type "float3" 0.6785804 0.6785804 0.6785804 ;
	setAttr ".cel[58].ep" 0.64265227317810059;
	setAttr ".cel[58].ec" -type "float3" 0.90477389 0.90477389 0.90477389 ;
	setAttr ".cel[59].ep" 0.64525055885314941;
	setAttr ".cel[59].ec" -type "float3" 0.57905531 0.57905531 0.57905531 ;
	setAttr ".cel[60].ep" 0.65159344673156738;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.68113362789154053;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.68976062536239624;
	setAttr ".cel[62].ec" -type "float3" 0.56668591 0.56668591 0.56668591 ;
	setAttr ".cel[63].ep" 0.69300979375839233;
	setAttr ".cel[63].ec" -type "float3" 0.7555812 0.7555812 0.7555812 ;
	setAttr ".cel[64].ep" 0.69681912660598755;
	setAttr ".cel[64].ec" -type "float3" 0.48357198 0.48357198 0.48357198 ;
	setAttr ".cel[65].ep" 0.70611840486526489;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.74353742599487305;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.74995154142379761;
	setAttr ".cel[67].ec" -type "float3" 0.67366564 0.67366564 0.67366564 ;
	setAttr ".cel[68].ep" 0.75236725807189941;
	setAttr ".cel[68].ec" -type "float3" 0.89822084 0.89822084 0.89822084 ;
	setAttr ".cel[69].ep" 0.75519943237304688;
	setAttr ".cel[69].ec" -type "float3" 0.57486135 0.57486135 0.57486135 ;
	setAttr ".cel[70].ep" 0.76211333274841309;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.78692090511322021;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.79578524827957153;
	setAttr ".cel[72].ec" -type "float3" 0.52332801 0.52332801 0.52332801 ;
	setAttr ".cel[73].ep" 0.79912376403808594;
	setAttr ".cel[73].ec" -type "float3" 0.69777066 0.69777066 0.69777066 ;
	setAttr ".cel[74].ep" 0.80303788185119629;
	setAttr ".cel[74].ec" -type "float3" 0.44657323 0.44657323 0.44657323 ;
	setAttr ".cel[75].ep" 0.81259298324584961;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.85129767656326294;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.85962790250778198;
	setAttr ".cel[77].ec" -type "float3" 0.68926501 0.68926501 0.68926501 ;
	setAttr ".cel[78].ep" 0.86276525259017944;
	setAttr ".cel[78].ec" -type "float3" 0.91902 0.91902 0.91902 ;
	setAttr ".cel[79].ep" 0.86644357442855835;
	setAttr ".cel[79].ec" -type "float3" 0.58817279 0.58817279 0.58817279 ;
	setAttr ".cel[80].ep" 0.8754228949546814;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.90379321575164795;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.91272985935211182;
	setAttr ".cel[82].ec" -type "float3" 0.62965918 0.62965918 0.62965918 ;
	setAttr ".cel[83].ep" 0.91609567403793335;
	setAttr ".cel[83].ec" -type "float3" 0.83954561 0.83954561 0.83954561 ;
	setAttr ".cel[84].ep" 0.92004173994064331;
	setAttr ".cel[84].ec" -type "float3" 0.53730917 0.53730917 0.53730917 ;
	setAttr ".cel[85].ep" 0.92967480421066284;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.96394979953765869;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.97198313474655151;
	setAttr ".cel[87].ec" -type "float3" 0.56921798 0.56921798 0.56921798 ;
	setAttr ".cel[88].ep" 0.97500866651535034;
	setAttr ".cel[88].ec" -type "float3" 0.75895733 0.75895733 0.75895733 ;
	setAttr ".cel[89].ep" 0.97855585813522339;
	setAttr ".cel[89].ec" -type "float3" 0.48573267 0.48573267 0.48573267 ;
	setAttr ".cel[90].ep" 0.98721516132354736;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 1;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialPaleBeechSoftPatchX";
	rename -uid "4FDC718C-BF4D-A075-5019-83A1169D7B1A";
	setAttr -s 3 ".i1[2]"  -0.012642757;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechSoftPatchX0";
	rename -uid "D086B94D-4A41-85E4-5983-1FAA9B807CE8";
	setAttr ".i2" 1.327437089465912;
createNode multDL -n "MaterialPaleBeechSoftPatchX1";
	rename -uid "4B6BD4F3-324A-1E36-6D93-33856936C3CE";
	setAttr ".i2" -0.18655911656845234;
createNode plusMinusAverage -n "MaterialPaleBeechSoftPatchY";
	rename -uid "EE4C1460-194F-64A9-5CE9-9D8E22FADCB0";
	setAttr -s 3 ".i1[2]"  -0.69116008;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechSoftPatchY0";
	rename -uid "0D6BA3EB-E149-1788-9CC2-2B889D06F87D";
	setAttr ".i2" 0.20082698551235995;
createNode multDL -n "MaterialPaleBeechSoftPatchY1";
	rename -uid "34A4F686-4C4A-A6E9-A462-1DAA664E1626";
	setAttr ".i2" 1.4289582521523383;
createNode multDL -n "MaterialPaleBeechSoftPatchUU";
	rename -uid "217BE7DA-A947-D755-528B-EC9AD1DC894C";
createNode multDL -n "MaterialPaleBeechSoftPatchVV";
	rename -uid "58CC7C9E-3348-3827-DB8B-E99D2D6A0C52";
createNode plusMinusAverage -n "MaterialPaleBeechSoftPatchRadius";
	rename -uid "AE8E95E1-6248-74FC-CFC3-83B022A8631F";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechSoftPatchRadius0";
	rename -uid "FBB953A4-0A45-5CA5-235F-51A72F2339CB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechSoftPatchRadius1";
	rename -uid "90E1FC7C-534E-BDC0-8EC4-87809814D406";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPaleBeechBoundary";
	rename -uid "9812E6BB-314F-0B25-71CF-10BDEB64BEC1";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleBeechBoundary0";
	rename -uid "AF125B3A-7C43-9317-5475-ECA0804C91AC";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialPaleBeechBoundary1";
	rename -uid "D16DFE59-1742-B7B6-DBE0-9C848A216C8F";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialPaleBeechBoundary2";
	rename -uid "6C12F587-2F46-019A-8657-B09720EE6D57";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialPaleBeechDisintegratedLimit";
	rename -uid "171EA119-CB4C-1CF3-472F-EEAF2B10EB7C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPaleBeechDisintegrated";
	rename -uid "849197E3-9E46-7C51-FFA3-1AA12B7AC360";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialPaleBeechCarpentry";
	rename -uid "1E4128FF-BC4E-10A2-E958-8DA15BBDEDD4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPaleBeechCarpentry0";
	rename -uid "9C57FE77-7E4D-05F8-4311-A484E85C8B54";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialPaleBeechCarpentry1";
	rename -uid "5CD07E26-3F42-0B4C-25F0-629784F44DAB";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialPaleBeechCarpentry2";
	rename -uid "8C66205B-1549-6177-AD77-A6A0A568623C";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialPaleBeechCarpentry3";
	rename -uid "16C7DB64-FF4D-FADF-7465-9F93DEDDCAC4";
	setAttr ".i2" 0.17;
createNode noise -n "MaterialPaleBeechLongBundles";
	rename -uid "326A69A8-E94C-EE15-846E-B289DF9C440B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.54000002145767212;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialPaleBeechLongBundlesMatrix";
	rename -uid "C3ECEA6A-164D-E2C9-FEC6-F9A7C51BB697";
	setAttr ".re" -type "float2" 51 7 ;
	setAttr ".of" -type "float2" 0.11257935 0.54119873 ;
	setAttr ".r" -8;
createNode clamp -n "MaterialPaleBeechPithLimit";
	rename -uid "A228B4ED-3C4B-5CF7-A39F-2096546F0259";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPaleBeechPith";
	rename -uid "C46D238B-A74C-80F7-D5F5-58B725312479";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[3].ep" 0.37999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.99000001 0.99000001 0.99000001 ;
createNode plusMinusAverage -n "MaterialPaleBeechPale";
	rename -uid "57322C1C-6E4B-3897-0F93-EA8AEE7546A2";
	setAttr -s 5 ".i1[4]"  0.25;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPaleBeechPale0";
	rename -uid "82EEEBB6-9F4C-1189-B4AA-A9A700BD5700";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialPaleBeechPale1";
	rename -uid "C8F77472-9049-C913-FB5B-64A9027243D3";
	setAttr ".i2" 0.43;
createNode multDL -n "MaterialPaleBeechPale2";
	rename -uid "B48E34B5-3F4C-305C-D317-33BA8A0D82C3";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialPaleBeechPale3";
	rename -uid "0CDB2877-1A4E-5514-98D4-1891B006EFA7";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialPaleBeechRaised";
	rename -uid "3DDB42AA-F74E-A2BF-4086-C794597834C9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialPaleBeechRaised0";
	rename -uid "0B8D2B78-3140-9EDB-B078-A3BDED9BDC53";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialPaleBeechRaised1";
	rename -uid "AFFA80E5-7A44-3364-3BF1-459F4FB025B2";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialPaleBeechRaised2";
	rename -uid "568270E4-364B-05DD-37ED-93A5061DC02E";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialPaleBeechRaised3";
	rename -uid "9D29ADFC-D540-9575-44D4-3FB57053046A";
	setAttr ".i2" 0.05;
createNode plusMinusAverage -n "MaterialPaleBeechMatting";
	rename -uid "919CEA88-F04B-5390-F3D1-41AB445907FE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialPaleBeechMatting0";
	rename -uid "E0AFACE4-1E41-357A-58B5-CE9D798080B0";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialPaleBeechMatting1";
	rename -uid "EB9402BC-304D-175B-D257-AC89AA0D6624";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialPaleBeechMatting2";
	rename -uid "CDD5D9D6-C943-6599-1235-E399A1DA9F36";
	setAttr ".i2" 0.31;
createNode plusMinusAverage -n "MaterialPaleBeechOldBoard";
	rename -uid "8B4EF186-AB46-36C7-9B08-DA99A3002F2D";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialPaleBeechOldBoard0";
	rename -uid "2A9E18D4-C149-8462-96C6-C9B9419D27D8";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialPaleBeechFibres";
	rename -uid "6D19E4C9-574D-60BE-83A6-DD912CF1048A";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechFibres0";
	rename -uid "DBD90AEF-6F49-BE5B-B8E0-67B7A22B761C";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialPaleBeechFibres1";
	rename -uid "37E9B1C4-A44C-2321-88B5-F9B84B3F0FC7";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialPaleBeechStainDifference";
	rename -uid "5E938714-544B-CD65-6E3B-AEA63D00FE84";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechStainDifference0";
	rename -uid "7C264F71-3C46-F30F-3A21-5CA090685455";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechStainDifference1";
	rename -uid "0BA3A2EC-3C4E-8F1A-2E5E-5B927E6B7067";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPaleBeechStainAmount";
	rename -uid "6D41B4D3-D44D-35B4-53F6-BF90C8A9D637";
createNode plusMinusAverage -n "MaterialPaleBeechStain";
	rename -uid "725EC752-9E49-9E08-A16D-44800A433585";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechStain0";
	rename -uid "FE5474A9-DB47-1ACA-4C24-70BFDAF005B6";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechStain1";
	rename -uid "795DDA5F-964F-E8C6-D5BF-97A17195F03B";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPaleBeechFibrousDamageDifference";
	rename -uid "8FBCCE9D-F341-176C-F84B-CD82D92304DB";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechFibrousDamageDifference0";
	rename -uid "42F0F332-B743-C428-E130-F69242DC8405";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechFibrousDamageDifference1";
	rename -uid "D7890DDB-C04A-3BF0-5E8D-FA88F02D9CA1";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPaleBeechFibrousDamageAmount";
	rename -uid "6DDB343A-0047-0910-724F-EFB9BCF7172A";
createNode plusMinusAverage -n "MaterialPaleBeechFibrousDamage";
	rename -uid "D88FDFC2-9449-2053-0ED3-D49BDCACBA6E";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechFibrousDamage0";
	rename -uid "F9EC8110-2E41-C627-21D1-34991CDC2389";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechFibrousDamage1";
	rename -uid "84A9E0DF-6F44-AC34-3359-8ABF749CA6F6";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialPaleBeechLossOfFinishDifference";
	rename -uid "B72D1656-5B46-42B3-CC86-1CB2C3523E13";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechLossOfFinishDifference0";
	rename -uid "312DC5F3-2645-181B-16D8-A1A81677C166";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechLossOfFinishDifference1";
	rename -uid "197B851E-EB43-EF08-6D8A-BC9F72CC7654";
	setAttr ".i2" -1;
createNode multDL -n "MaterialPaleBeechLossOfFinishAmount";
	rename -uid "7F75A109-1645-AD4B-7065-A1842CDADB19";
createNode plusMinusAverage -n "MaterialPaleBeechLossOfFinish";
	rename -uid "2E0D22BF-E043-8399-69BB-868D808607E0";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialPaleBeechLossOfFinish0";
	rename -uid "06824FFC-024E-1DA4-EE08-03A6E8345974";
	setAttr ".i2" 1;
createNode multDL -n "MaterialPaleBeechLossOfFinish1";
	rename -uid "CD2ACBDA-CE4B-7EB2-D298-FEBB48DB9871";
	setAttr ".i2" 1;
createNode clamp -n "MaterialPaleBeechColourInputLimit";
	rename -uid "6A93A953-1547-F560-66F4-71B28BAE742C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialPaleBeechReliefInputLimit";
	rename -uid "8FFDEE90-8541-0D04-3F65-988DF2F4BC63";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialPaleBeechFinishInputLimit";
	rename -uid "93CA33A0-DC42-9F0A-63F1-71943D81E7E3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialPaleBeechBody";
	rename -uid "AE70CDBC-3A4D-2C41-DEFF-A0947319DDF3";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.056128491 0.01850022 0.012983033 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.2158605 0.088655584 0.052860647 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.47353148 0.2704978 0.15292615 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.78353781 0.65837485 0.43965718 ;
createNode ramp -n "MaterialPaleBeechFinish";
	rename -uid "96A8C158-DD42-1526-85AC-6BB3CED38A76";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.69499999 0.69499999 0.69499999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.5 0.5 0.5 ;
createNode ramp -n "MaterialPaleBeechFieldSection";
	rename -uid "7FC25CDD-3949-F241-76B7-53872B8EC35B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialPaleBeech";
	rename -uid "20FBEAE2-2146-7BC8-3ED5-09909CE9EB01";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 14.7 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 21.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.85399999999999987 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 42 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 7.03 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.208 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4780000448226929;
	setAttr ".specular_anisotropy" 0.31799998879432678;
	setAttr ".subsurface" 0.18999999761581421;
	setAttr ".subsurface_scale" 0.074;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [14.7, 21.8, 0.8539999999999999], \"componentUuid\": \"25e32bb8-b9bc-5da6-8195-c2fece034892\", \"composition\": \"Bleached beech and displaced splinters\", \"depthCm\": 0.8539999999999999, \"digest\": \"3c1749897623b4eaed28c88c2d4c8029daad116905536ac04fc197d5cc85ee23\", \"domain\": \"surfaceHeight\", \"evidence\": \"Exposed pale fibres cross a rent in reddish wood. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"White timber loss\", \"fineMm\": 0.208, \"finish\": \"Matte cream at the split over pale blush grain\", \"heightCm\": 21.8, \"high\": 0.89, \"ior\": 1.478, \"key\": \"PaleBeech\", \"largeMm\": 42, \"layerUuid\": \"7162d643-c01c-591b-9388-a4690331308f\", \"liquid\": false, \"low\": 0.5, \"midMm\": 7.03, \"name\": \"Beech stump, lifted pale fibres\", \"objectUuid\": \"3d82d36f-7a79-5557-af06-af4364b54a49\", \"offset\": 0.076, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Beneath a fallen trunk at the shaded edge of a bank\", \"placementRules\": {\"opposite\": null, \"phase\": \"split\", \"pores\": \"unresolved\", \"position\": [0.076, 0.473, 0.746, 0.693], \"profile\": {\"angle\": -8, \"count\": 9, \"warp\": 0.072}, \"seat\": \"3cb5e871-f4a2-53a7-8793-ccf40067c40d\", \"side\": 1, \"support\": {\"asset\": \"Beech\", \"book\": \"Joiner\", \"digest\": \"bfb6976066f7086e3be39b078af2fb40d11b85da759cfc00aeae9eb538de9687\", \"kind\": \"support\", \"uuid\": \"7ef6fd3f-4a98-52d4-9560-4fc36ced1e13\"}}, \"process\": \"study_fungus_strands\", \"runs\": 9, \"settings\": {\"anisotropy\": 0.318, \"coat\": 0.01, \"subsurface\": 0.19, \"subsurfaceMm\": 0.74}, \"sources\": [\"https://www.spab.org.uk/advice/timber-decaying-fungi\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Coarse bundles on a broken face\", \"tones\": [\"43251e\", \"805441\", \"b78e6d\", \"e5d4b1\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"c779bfee-3dc6-5a92-9208-5cb504ee3f9d\", \"warpFraction\": 0.072, \"widthCm\": 14.7}");
createNode bump2d -n "MaterialPaleBeechImpression";
	rename -uid "14B4B39B-124C-D597-C4A2-888B2CFE9375";
	setAttr ".bd" 0.85399997234344482;
createNode shadingEngine -n "MaterialPaleBeechCasting";
	rename -uid "B1FBEC50-B544-3BEC-0977-C7B02B275287";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "68D2823E-6044-7F3B-D200-C38FACB30C6F";
createNode polyCube -n "polyCube6";
	rename -uid "70E14DEA-684E-6CC0-D604-E194B1C11F33";
	setAttr ".w" 14.7;
	setAttr ".h" 3.234;
	setAttr ".d" 21.8;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel6";
	rename -uid "65692B9E-EE40-FBC2-2310-82A52FA427B4";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialPaleBeechRead";
	rename -uid "BF755968-A544-CD0F-22A3-16842BE00B70";
	setAttr ".i1" -type "float3" 0.21576333 0.5 1 ;
createNode ramp -n "MaterialBastRagBreadth";
	rename -uid "1CD60E15-6546-29D2-01F5-CF92E9E67141";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBastRagBreadthFrame";
	rename -uid "D16F5B22-B846-AF03-2FE7-81A0A226B447";
createNode ramp -n "MaterialBastRagLength";
	rename -uid "389BD9C8-B647-52A9-87AD-988DAE3F9D91";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialBastRagLengthFrame";
	rename -uid "FD0C57D8-C346-BC6C-8559-628379459F7E";
createNode noise -n "MaterialBastRagColourCloud";
	rename -uid "840D55EE-744F-F7A0-CA37-E69510777B15";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBastRagColourCloudMatrix";
	rename -uid "4FF12EBE-F742-C7F5-7D8D-9F9580E75785";
	setAttr ".re" -type "float2" 1 3 ;
	setAttr ".of" -type "float2" 0.3762207 0.73304749 ;
createNode noise -n "MaterialBastRagVelour";
	rename -uid "2432A1A6-C240-8810-EAAF-FDB3E72C5160";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBastRagVelourMatrix";
	rename -uid "31522158-4B40-A795-1830-31841A9104DD";
	setAttr ".re" -type "float2" 19 45 ;
	setAttr ".of" -type "float2" 0.44152832 0.37918091 ;
createNode noise -n "MaterialBastRagFinalTooth";
	rename -uid "6AC16612-DE40-DD82-A0A9-BD84BFA7F83B";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBastRagFinalToothMatrix";
	rename -uid "46AA832A-544F-4739-D334-3C8D4707595A";
	setAttr ".re" -type "float2" 245 712 ;
	setAttr ".of" -type "float2" 0.42752075 0.38546753 ;
createNode noise -n "MaterialBastRagWoodRuns";
	rename -uid "F1AEBE44-9A44-6C32-07FD-F7BE69506259";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBastRagWoodRunsMatrix";
	rename -uid "CAF835CB-904E-086E-03F5-9EB95473A2E7";
	setAttr ".re" -type "float2" 50 11 ;
	setAttr ".of" -type "float2" 0.26387024 0.23931885 ;
	setAttr ".r" 7;
createNode noise -n "MaterialBastRagSkips";
	rename -uid "FA2EE320-6249-C11C-ECDF-72AD45F5EE91";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBastRagSkipsMatrix";
	rename -uid "962CB736-9940-2430-363F-A8BF05F5D77E";
	setAttr ".re" -type "float2" 47 7 ;
	setAttr ".of" -type "float2" 0.22865295 0.48500061 ;
	setAttr ".r" 7;
createNode noise -n "MaterialBastRagKnotRotation";
	rename -uid "B5CFA586-8943-0D0F-95F7-D9BE7FA4A3A7";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialBastRagKnotRotationMatrix";
	rename -uid "F58C6CE2-AC40-B5E8-616F-019387C32EA2";
	setAttr ".re" -type "float2" 1 2 ;
	setAttr ".of" -type "float2" 0.63847351 0.45503235 ;
createNode plusMinusAverage -n "MaterialBastRagVerticalWander";
	rename -uid "318A057F-2E4C-F5B6-BDC2-268090779BC1";
	setAttr -s 4 ".i1[3]"  -0.076959997;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBastRagVerticalWander0";
	rename -uid "A951CF90-3345-92CE-6BB1-19B9B8FF3033";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagVerticalWander1";
	rename -uid "011AB477-4749-FC51-A382-D49AAC0AECE2";
	setAttr ".i2" 0.13616;
createNode multDL -n "MaterialBastRagVerticalWander2";
	rename -uid "ACA02FF3-9A46-6AF9-684F-E486FA0B13EF";
	setAttr ".i2" 0.017759999999999998;
createNode plusMinusAverage -n "MaterialBastRagCrossBreak";
	rename -uid "96604CAB-734A-EA12-8735-21BBD8B79E36";
	setAttr -s 4 ".i1[3]"  -0.050319999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBastRagCrossBreak0";
	rename -uid "F0CD33C3-6349-F08E-136B-0F93306FBC5C";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagCrossBreak1";
	rename -uid "826C32A4-9947-7965-0DFD-48853CE61A0E";
	setAttr ".i2" 0.08732;
createNode multDL -n "MaterialBastRagCrossBreak2";
	rename -uid "3645F8EE-AB47-91C0-7B58-97A11FE406CA";
	setAttr ".i2" 0.013319999999999999;
createNode clamp -n "MaterialBastRagEarlywoodLimit";
	rename -uid "52901507-FF4C-1B6D-3485-919932F1EC1F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBastRagEarlywood";
	rename -uid "CDA60174-784D-BBEA-5F53-3B9DF2254A2F";
	setAttr ".in" 2;
	setAttr -s 122 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.020744316279888153;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.025382110849022865;
	setAttr ".cel[2].ec" -type "float3" 0.63727349 0.63727349 0.63727349 ;
	setAttr ".cel[3].ep" 0.027128811925649643;
	setAttr ".cel[3].ec" -type "float3" 0.84969801 0.84969801 0.84969801 ;
	setAttr ".cel[4].ep" 0.02917666919529438;
	setAttr ".cel[4].ec" -type "float3" 0.54380673 0.54380673 0.54380673 ;
	setAttr ".cel[5].ep" 0.034175850450992584;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.060302015393972397;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.06596732884645462;
	setAttr ".cel[7].ec" -type "float3" 0.62449569 0.62449569 0.62449569 ;
	setAttr ".cel[8].ep" 0.068101018667221069;
	setAttr ".cel[8].ec" -type "float3" 0.83266091 0.83266091 0.83266091 ;
	setAttr ".cel[9].ep" 0.070602588355541229;
	setAttr ".cel[9].ec" -type "float3" 0.53290302 0.53290302 0.53290302 ;
	setAttr ".cel[10].ep" 0.076709352433681488;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.094047561287879944;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.098642788827419281;
	setAttr ".cel[12].ec" -type "float3" 0.52879107 0.52879107 0.52879107 ;
	setAttr ".cel[13].ep" 0.10037346184253693;
	setAttr ".cel[13].ec" -type "float3" 0.70505476 0.70505476 0.70505476 ;
	setAttr ".cel[14].ep" 0.10240252315998077;
	setAttr ".cel[14].ec" -type "float3" 0.45123506 0.45123506 0.45123506 ;
	setAttr ".cel[15].ep" 0.10735582560300827;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.13834168016910553;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.14403411746025085;
	setAttr ".cel[17].ec" -type "float3" 0.6045109 0.6045109 0.6045109 ;
	setAttr ".cel[18].ep" 0.14617802202701569;
	setAttr ".cel[18].ec" -type "float3" 0.8060146 0.8060146 0.8060146 ;
	setAttr ".cel[19].ep" 0.14869154989719391;
	setAttr ".cel[19].ec" -type "float3" 0.51584935 0.51584935 0.51584935 ;
	setAttr ".cel[20].ep" 0.1548275500535965;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.1872805655002594;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.19186826050281525;
	setAttr ".cel[22].ec" -type "float3" 0.69264501 0.69264501 0.69264501 ;
	setAttr ".cel[23].ep" 0.19359609484672546;
	setAttr ".cel[23].ec" -type "float3" 0.92352664 0.92352664 0.92352664 ;
	setAttr ".cel[24].ep" 0.19562183320522308;
	setAttr ".cel[24].ec" -type "float3" 0.59105706 0.59105706 0.59105706 ;
	setAttr ".cel[25].ep" 0.20056700706481934;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.2277594655752182;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.23298636078834534;
	setAttr ".cel[27].ec" -type "float3" 0.68918204 0.68918204 0.68918204 ;
	setAttr ".cel[28].ep" 0.23495492339134216;
	setAttr ".cel[28].ec" -type "float3" 0.91890943 0.91890943 0.91890943 ;
	setAttr ".cel[29].ep" 0.23726290464401245;
	setAttr ".cel[29].ec" -type "float3" 0.58810204 0.58810204 0.58810204 ;
	setAttr ".cel[30].ep" 0.24289707839488983;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.26578587293624878;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.2721220850944519;
	setAttr ".cel[32].ec" -type "float3" 0.59284049 0.59284049 0.59284049 ;
	setAttr ".cel[33].ep" 0.27450844645500183;
	setAttr ".cel[33].ec" -type "float3" 0.79045397 0.79045397 0.79045397 ;
	setAttr ".cel[34].ep" 0.27730625867843628;
	setAttr ".cel[34].ec" -type "float3" 0.50589055 0.50589055 0.50589055 ;
	setAttr ".cel[35].ep" 0.28413620591163635;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.30697193741798401;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.31248006224632263;
	setAttr ".cel[37].ec" -type "float3" 0.61604059 0.61604059 0.61604059 ;
	setAttr ".cel[38].ep" 0.31455454230308533;
	setAttr ".cel[38].ec" -type "float3" 0.82138747 0.82138747 0.82138747 ;
	setAttr ".cel[39].ep" 0.31698670983314514;
	setAttr ".cel[39].ec" -type "float3" 0.52568799 0.52568799 0.52568799 ;
	setAttr ".cel[40].ep" 0.32292404770851135;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.35049360990524292;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.35439556837081909;
	setAttr ".cel[42].ec" -type "float3" 0.58695352 0.58695352 0.58695352 ;
	setAttr ".cel[43].ep" 0.35586515069007874;
	setAttr ".cel[43].ec" -type "float3" 0.78260469 0.78260469 0.78260469 ;
	setAttr ".cel[44].ep" 0.35758808255195618;
	setAttr ".cel[44].ec" -type "float3" 0.50086701 0.50086701 0.50086701 ;
	setAttr ".cel[45].ep" 0.36179408431053162;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.39227569103240967;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.39643990993499756;
	setAttr ".cel[47].ec" -type "float3" 0.59231389 0.59231389 0.59231389 ;
	setAttr ".cel[48].ep" 0.39800822734832764;
	setAttr ".cel[48].ec" -type "float3" 0.78975189 0.78975189 0.78975189 ;
	setAttr ".cel[49].ep" 0.39984697103500366;
	setAttr ".cel[49].ec" -type "float3" 0.50544119 0.50544119 0.50544119 ;
	setAttr ".cel[50].ep" 0.40433567762374878;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.43202695250511169;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.43817797303199768;
	setAttr ".cel[52].ec" -type "float3" 0.68826717 0.68826717 0.68826717 ;
	setAttr ".cel[53].ep" 0.44049456715583801;
	setAttr ".cel[53].ec" -type "float3" 0.91768956 0.91768956 0.91768956 ;
	setAttr ".cel[54].ep" 0.44321060180664062;
	setAttr ".cel[54].ec" -type "float3" 0.58732128 0.58732128 0.58732128 ;
	setAttr ".cel[55].ep" 0.44984093308448792;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.46825388073921204;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.4748135507106781;
	setAttr ".cel[57].ec" -type "float3" 0.53890157 0.53890157 0.53890157 ;
	setAttr ".cel[58].ep" 0.47728407382965088;
	setAttr ".cel[58].ec" -type "float3" 0.71853542 0.71853542 0.71853542 ;
	setAttr ".cel[59].ep" 0.48018056154251099;
	setAttr ".cel[59].ec" -type "float3" 0.45986268 0.45986268 0.45986268 ;
	setAttr ".cel[60].ep" 0.48725137114524841;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.5093235969543457;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.51400452852249146;
	setAttr ".cel[62].ec" -type "float3" 0.51066077 0.51066077 0.51066077 ;
	setAttr ".cel[63].ep" 0.51576745510101318;
	setAttr ".cel[63].ec" -type "float3" 0.68088102 0.68088102 0.68088102 ;
	setAttr ".cel[64].ep" 0.5178343653678894;
	setAttr ".cel[64].ec" -type "float3" 0.43576387 0.43576387 0.43576387 ;
	setAttr ".cel[65].ep" 0.52288001775741577;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.56241190433502197;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.56641972064971924;
	setAttr ".cel[67].ec" -type "float3" 0.55451161 0.55451161 0.55451161 ;
	setAttr ".cel[68].ep" 0.56792914867401123;
	setAttr ".cel[68].ec" -type "float3" 0.73934883 0.73934883 0.73934883 ;
	setAttr ".cel[69].ep" 0.56969881057739258;
	setAttr ".cel[69].ec" -type "float3" 0.47318324 0.47318324 0.47318324 ;
	setAttr ".cel[70].ep" 0.57401889562606812;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.59326034784317017;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.59983843564987183;
	setAttr ".cel[72].ec" -type "float3" 0.71571416 0.71571416 0.71571416 ;
	setAttr ".cel[73].ep" 0.60231590270996094;
	setAttr ".cel[73].ec" -type "float3" 0.95428556 0.95428556 0.95428556 ;
	setAttr ".cel[74].ep" 0.6052204966545105;
	setAttr ".cel[74].ec" -type "float3" 0.61074275 0.61074275 0.61074275 ;
	setAttr ".cel[75].ep" 0.61231112480163574;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.63730412721633911;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.64166527986526489;
	setAttr ".cel[77].ec" -type "float3" 0.66717297 0.66717297 0.66717297 ;
	setAttr ".cel[78].ep" 0.64330780506134033;
	setAttr ".cel[78].ec" -type "float3" 0.88956398 0.88956398 0.88956398 ;
	setAttr ".cel[79].ep" 0.64523351192474365;
	setAttr ".cel[79].ec" -type "float3" 0.56932092 0.56932092 0.56932092 ;
	setAttr ".cel[80].ep" 0.64993453025817871;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.68359315395355225;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.68765127658843994;
	setAttr ".cel[82].ec" -type "float3" 0.5573982 0.5573982 0.5573982 ;
	setAttr ".cel[83].ep" 0.68917959928512573;
	setAttr ".cel[83].ec" -type "float3" 0.74319762 0.74319762 0.74319762 ;
	setAttr ".cel[84].ep" 0.6909714937210083;
	setAttr ".cel[84].ec" -type "float3" 0.47564647 0.47564647 0.47564647 ;
	setAttr ".cel[85].ep" 0.69534581899642944;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.72604101896286011;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.7306099534034729;
	setAttr ".cel[87].ec" -type "float3" 0.57243806 0.57243806 0.57243806 ;
	setAttr ".cel[88].ep" 0.73233073949813843;
	setAttr ".cel[88].ec" -type "float3" 0.76325077 0.76325077 0.76325077 ;
	setAttr ".cel[89].ep" 0.73434817790985107;
	setAttr ".cel[89].ec" -type "float3" 0.48848051 0.48848051 0.48848051 ;
	setAttr ".cel[90].ep" 0.73927313089370728;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.76066577434539795;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.76690977811813354;
	setAttr ".cel[92].ec" -type "float3" 0.71530342 0.71530342 0.71530342 ;
	setAttr ".cel[93].ep" 0.76926141977310181;
	setAttr ".cel[93].ec" -type "float3" 0.95373791 0.95373791 0.95373791 ;
	setAttr ".cel[94].ep" 0.77201849222183228;
	setAttr ".cel[94].ec" -type "float3" 0.61039227 0.61039227 0.61039227 ;
	setAttr ".cel[95].ep" 0.77874898910522461;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.80263173580169678;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.80785000324249268;
	setAttr ".cel[97].ec" -type "float3" 0.54731077 0.54731077 0.54731077 ;
	setAttr ".cel[98].ep" 0.80981528759002686;
	setAttr ".cel[98].ec" -type "float3" 0.72974765 0.72974765 0.72974765 ;
	setAttr ".cel[99].ep" 0.81211948394775391;
	setAttr ".cel[99].ec" -type "float3" 0.46703851 0.46703851 0.46703851 ;
	setAttr ".cel[100].ep" 0.81774431467056274;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.84855043888092041;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.85493260622024536;
	setAttr ".cel[102].ec" -type "float3" 0.53641695 0.53641695 0.53641695 ;
	setAttr ".cel[103].ep" 0.85733628273010254;
	setAttr ".cel[103].ec" -type "float3" 0.7152226 0.7152226 0.7152226 ;
	setAttr ".cel[104].ep" 0.86015439033508301;
	setAttr ".cel[104].ec" -type "float3" 0.45774245 0.45774245 0.45774245 ;
	setAttr ".cel[105].ep" 0.86703383922576904;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.88444364070892334;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.88842695951461792;
	setAttr ".cel[107].ec" -type "float3" 0.66693729 0.66693729 0.66693729 ;
	setAttr ".cel[108].ep" 0.88992714881896973;
	setAttr ".cel[108].ec" -type "float3" 0.88924968 0.88924968 0.88924968 ;
	setAttr ".cel[109].ep" 0.89168602228164673;
	setAttr ".cel[109].ec" -type "float3" 0.56911981 0.56911981 0.56911981 ;
	setAttr ".cel[110].ep" 0.89597976207733154;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.93861722946166992;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.94309151172637939;
	setAttr ".cel[112].ec" -type "float3" 0.66285396 0.66285396 0.66285396 ;
	setAttr ".cel[113].ep" 0.94477665424346924;
	setAttr ".cel[113].ec" -type "float3" 0.88380527 0.88380527 0.88380527 ;
	setAttr ".cel[114].ep" 0.94675230979919434;
	setAttr ".cel[114].ec" -type "float3" 0.56563538 0.56563538 0.56563538 ;
	setAttr ".cel[115].ep" 0.95157521963119507;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.96602374315261841;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.97147160768508911;
	setAttr ".cel[117].ec" -type "float3" 0.5558902 0.5558902 0.5558902 ;
	setAttr ".cel[118].ep" 0.97352337837219238;
	setAttr ".cel[118].ec" -type "float3" 0.74118698 0.74118698 0.74118698 ;
	setAttr ".cel[119].ep" 0.97592896223068237;
	setAttr ".cel[119].ec" -type "float3" 0.47435966 0.47435966 0.47435966 ;
	setAttr ".cel[120].ep" 0.98180133104324341;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 1;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialBastRagSoftPatchX";
	rename -uid "8FF244F4-EC48-A1C8-9251-93B88B1BE91B";
	setAttr -s 3 ".i1[2]"  -1.084763288;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagSoftPatchX0";
	rename -uid "346DB3A2-7F40-8530-941B-1394267F945D";
	setAttr ".i2" 1.791599551699137;
createNode multDL -n "MaterialBastRagSoftPatchX1";
	rename -uid "22BF0EFE-FA48-4A41-C164-59B6CA6F4DEA";
	setAttr ".i2" 0.21998076426921925;
createNode plusMinusAverage -n "MaterialBastRagSoftPatchY";
	rename -uid "D50A6833-C442-3109-7D9B-528D69850435";
	setAttr -s 3 ".i1[2]"  -1.034852862;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagSoftPatchY0";
	rename -uid "312C834F-D44E-2B31-81D1-A1AE621BCBAF";
	setAttr ".i2" -0.15930633124855878;
createNode multDL -n "MaterialBastRagSoftPatchY1";
	rename -uid "5E3FCA3E-C74E-0D0E-AAA7-DCB4B5096076";
	setAttr ".i2" 1.2974459498579372;
createNode multDL -n "MaterialBastRagSoftPatchUU";
	rename -uid "E9F74120-ED44-D398-491C-D49EC68180BF";
createNode multDL -n "MaterialBastRagSoftPatchVV";
	rename -uid "499D3142-1F4F-04DF-745D-BDBC07D3E467";
createNode plusMinusAverage -n "MaterialBastRagSoftPatchRadius";
	rename -uid "90DA367F-E643-B8A3-BEC0-8194D2BABF70";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagSoftPatchRadius0";
	rename -uid "577E5C7C-DE49-29C4-5C6F-8183FFB092F8";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagSoftPatchRadius1";
	rename -uid "20DCD92B-6E48-9F1C-684E-DE9A51197610";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBastRagBoundary";
	rename -uid "A8AAF0B5-B645-3946-0F28-0A8D3DB267AB";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBastRagBoundary0";
	rename -uid "B7D9EBF0-0C41-7A39-156E-73A5A52BAEEC";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialBastRagBoundary1";
	rename -uid "377D582C-C843-7970-3C90-80A73281654A";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialBastRagBoundary2";
	rename -uid "E2315BD5-494E-E4C3-05EF-C39AD21AD3F1";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialBastRagDisintegratedLimit";
	rename -uid "E414E9E8-0445-7D88-0DCB-D495F32C3301";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBastRagDisintegrated";
	rename -uid "21D903C2-C842-5ABA-D78C-89AC2A8EF1AB";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialBastRagCarpentry";
	rename -uid "0F580CAE-D84D-1B73-908C-9BBBE190B006";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBastRagCarpentry0";
	rename -uid "C0A3171A-3B4E-C4B1-498A-C5BDEC07266D";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialBastRagCarpentry1";
	rename -uid "FE3E5A77-DD42-4DB3-5FBC-7EB821396D7D";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialBastRagCarpentry2";
	rename -uid "8EFE6AC8-BF4D-E4F0-2D8E-428CF175E7F3";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialBastRagCarpentry3";
	rename -uid "1E05DB5E-644D-2AB6-C6D9-E2BDFE00F746";
	setAttr ".i2" 0.17;
createNode noise -n "MaterialBastRagLongBundles";
	rename -uid "7A52C4A3-B14C-3439-E097-8E8D28D2D9F3";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.54000002145767212;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialBastRagLongBundlesMatrix";
	rename -uid "502B4485-924A-E326-1D10-C984490E7159";
	setAttr ".re" -type "float2" 47 14 ;
	setAttr ".of" -type "float2" 0.89971924 0.57106018 ;
	setAttr ".r" 7;
createNode clamp -n "MaterialBastRagPithLimit";
	rename -uid "AE414AE2-D84E-7319-1F54-3FB2DD85CDB2";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBastRagPith";
	rename -uid "F30A3759-C447-A639-C804-989D3BF5D7BD";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.079999998211860657;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.18000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.57999998 0.57999998 0.57999998 ;
	setAttr ".cel[3].ep" 0.37999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.73000001907348633;
	setAttr ".cel[4].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0.99000001 0.99000001 0.99000001 ;
createNode plusMinusAverage -n "MaterialBastRagPale";
	rename -uid "77482DC7-B046-9A14-0C45-8BA72ABBEE58";
	setAttr -s 5 ".i1[4]"  0.25;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBastRagPale0";
	rename -uid "394A9AF8-A047-79A0-A50A-7FBE45197894";
	setAttr ".i2" 0.18;
createNode multDL -n "MaterialBastRagPale1";
	rename -uid "88B18BA1-C04D-7527-A1A0-D18F3A9A10FB";
	setAttr ".i2" 0.43;
createNode multDL -n "MaterialBastRagPale2";
	rename -uid "9A311EFF-C445-9468-8186-52AE7D616132";
	setAttr ".i2" 0.23;
createNode multDL -n "MaterialBastRagPale3";
	rename -uid "8890ADF2-AC44-E573-EDDE-52B7A4152E0F";
	setAttr ".i2" 0.12;
createNode plusMinusAverage -n "MaterialBastRagRaised";
	rename -uid "0932E5FE-4648-9C63-DE0D-A3858569DBD4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialBastRagRaised0";
	rename -uid "C7FFB24C-E54B-0E07-2761-EF8D8AD1D898";
	setAttr ".i2" 0.58;
createNode multDL -n "MaterialBastRagRaised1";
	rename -uid "6C10AB6D-5940-479E-BE46-44B1DCD76375";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialBastRagRaised2";
	rename -uid "5A0CAFBD-194E-1BE4-3BB8-27B4E6FDE4E8";
	setAttr ".i2" 0.13;
createNode multDL -n "MaterialBastRagRaised3";
	rename -uid "8AB23B51-4C42-B53E-ECA3-7F91F394FCA2";
	setAttr ".i2" 0.05;
createNode plusMinusAverage -n "MaterialBastRagMatting";
	rename -uid "62A735A4-754C-8F15-07AD-C49A31F57682";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialBastRagMatting0";
	rename -uid "F4265F73-294E-C740-ECAF-AA99B57422BB";
	setAttr ".i2" 0.42;
createNode multDL -n "MaterialBastRagMatting1";
	rename -uid "EAF9DB98-684E-A10C-550F-EFABB3C08FA8";
	setAttr ".i2" 0.27;
createNode multDL -n "MaterialBastRagMatting2";
	rename -uid "1E63525A-F443-A9D8-0109-5C8218299E80";
	setAttr ".i2" 0.31;
createNode plusMinusAverage -n "MaterialBastRagOldBoard";
	rename -uid "94B367E7-9547-6A4C-DDF9-9FA9A597DEA2";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialBastRagOldBoard0";
	rename -uid "439530E4-E14B-E714-9071-DB9FF84E0C98";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialBastRagFibres";
	rename -uid "9CBA1FAE-2143-F635-8F0B-C88FD15F6F6C";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagFibres0";
	rename -uid "460C02EB-D245-63F4-65D2-62AE6CF6C72D";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialBastRagFibres1";
	rename -uid "1EC2922E-0243-FF77-B0D9-61A799403068";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialBastRagStainDifference";
	rename -uid "BF032388-FB45-D1DC-6C4B-829FFC374E2E";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagStainDifference0";
	rename -uid "CCF3531B-734E-41E2-0DE6-B6ABAF0B1CFD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagStainDifference1";
	rename -uid "4698EE96-9845-5D6A-93AD-FF87201C0B5A";
	setAttr ".i2" -1;
createNode multDL -n "MaterialBastRagStainAmount";
	rename -uid "C48EF0B4-184E-528B-B493-1CBAC61041EB";
createNode plusMinusAverage -n "MaterialBastRagStain";
	rename -uid "987F80F4-4846-5D8B-64C9-8EA4E9C0864E";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagStain0";
	rename -uid "9E09A667-2C46-21E2-CA83-2EBB866A459E";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagStain1";
	rename -uid "1ADAB66A-2741-9680-6D48-1A89D8616EAA";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBastRagFibrousDamageDifference";
	rename -uid "BC6256C8-9A4A-9E2C-6E29-AA80DB862574";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagFibrousDamageDifference0";
	rename -uid "742BCF4A-8541-6EB3-7F20-C1B589D60AAF";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagFibrousDamageDifference1";
	rename -uid "C9B75066-D84D-1834-F93C-9A8385531CDF";
	setAttr ".i2" -1;
createNode multDL -n "MaterialBastRagFibrousDamageAmount";
	rename -uid "F1E3D0D5-F14B-715E-F56B-0D9889D5CE7E";
createNode plusMinusAverage -n "MaterialBastRagFibrousDamage";
	rename -uid "E3972E27-3443-E60A-C837-6380C6128983";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagFibrousDamage0";
	rename -uid "05F6FBB0-CC4F-5329-7194-C28358D6AB66";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagFibrousDamage1";
	rename -uid "CFB20321-C243-5997-C8FA-5DB5ED09793C";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialBastRagLossOfFinishDifference";
	rename -uid "FC88662F-E84C-AC8E-DC9F-CEAB823D52D7";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagLossOfFinishDifference0";
	rename -uid "B35F6C62-374F-2C30-316B-65B93669F484";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagLossOfFinishDifference1";
	rename -uid "675A69D7-8A4C-D529-87D6-09A66C15D1F8";
	setAttr ".i2" -1;
createNode multDL -n "MaterialBastRagLossOfFinishAmount";
	rename -uid "1B77C4D1-F240-400E-C717-4CB51E422A0A";
createNode plusMinusAverage -n "MaterialBastRagLossOfFinish";
	rename -uid "81C35ED9-9548-2B86-ACCF-B9AE1B4AAAAA";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialBastRagLossOfFinish0";
	rename -uid "853B0FCA-F943-BE5D-BD9B-07A426DBAE62";
	setAttr ".i2" 1;
createNode multDL -n "MaterialBastRagLossOfFinish1";
	rename -uid "2EF44E35-9346-73E3-7DEE-2E81D29BC6A2";
	setAttr ".i2" 1;
createNode clamp -n "MaterialBastRagColourInputLimit";
	rename -uid "CA0574BF-EB45-0693-349F-AB8D30022043";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBastRagReliefInputLimit";
	rename -uid "30C26D00-334D-DF30-B905-81A63EDF9648";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialBastRagFinishInputLimit";
	rename -uid "55E97882-4046-CE5E-716D-5DA866CA9189";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialBastRagBody";
	rename -uid "ADE954B2-7145-AE75-9B21-B6B44B2C9146";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.039546236 0.015208514 0.006048833 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.1682694 0.082282707 0.026241222 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.44520119 0.27467731 0.10224173 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.73046076 0.63759685 0.42869049 ;
createNode ramp -n "MaterialBastRagFinish";
	rename -uid "70542B3B-0B41-B42A-D9BB-49AF499B769F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.69499999 0.69499999 0.69499999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.5 0.5 0.5 ;
createNode ramp -n "MaterialBastRagFieldSection";
	rename -uid "964BC2C4-ED4E-F143-0629-E3942C09BC8A";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialBastRag";
	rename -uid "3C09D7D0-8B41-8A78-5ED3-A99CFAA5EDB1";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 11.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.211 -min 0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 17.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 1.83 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.143 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4780000448226929;
	setAttr ".specular_anisotropy" 0.31799998879432678;
	setAttr ".subsurface" 0.18999999761581421;
	setAttr ".subsurface_scale" 0.074;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [3.5, 11.4, 0.211], \"componentUuid\": \"abf4c050-1cb5-5146-b862-3221f59ea689\", \"composition\": \"Willow slivers and pale inner surface\", \"depthCm\": 0.211, \"digest\": \"96307d9b56c2f9793952b5f686723046196600864e40f9a68b7a7884dc1fd49f\", \"domain\": \"surfaceHeight\", \"evidence\": \"Pale curling strips on exposed hardwood. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"White timber loss\", \"fineMm\": 0.143, \"finish\": \"Flaking longitudinal fibres\", \"heightCm\": 11.4, \"high\": 0.89, \"ior\": 1.478, \"key\": \"BastRag\", \"largeMm\": 17.4, \"layerUuid\": \"732c0c08-ff61-5e11-98c4-bed9d99ade54\", \"liquid\": false, \"low\": 0.5, \"midMm\": 1.83, \"name\": \"Willow, flaked fibre strips\", \"objectUuid\": \"6a457fe8-f828-5620-a30a-26cee1d6b788\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Wet heel of an abandoned basket as it dries\", \"placementRules\": {\"opposite\": null, \"phase\": \"flaking\", \"pores\": \"unresolved\", \"position\": [0.5, 0.859, 0.554, 0.765], \"profile\": {\"angle\": 7, \"count\": 12, \"warp\": 0.148}, \"seat\": \"54c81277-3fc3-529f-8c11-621b0cae937b\", \"side\": 1, \"support\": {\"asset\": \"SplitWillow\", \"book\": \"Joiner\", \"digest\": \"0b43732dfd04e0921213971053482ffd30950165a64f45fc51c1847b9f64ec91\", \"kind\": \"support\", \"uuid\": \"7f2503c5-29b6-5652-89da-c3dae4e1b864\"}}, \"process\": \"study_fungus_strands\", \"runs\": 12, \"settings\": {\"anisotropy\": 0.318, \"coat\": 0.01, \"subsurface\": 0.19, \"subsurfaceMm\": 0.74}, \"sources\": [\"https://www.spab.org.uk/advice/timber-decaying-fungi\", \"https://www.newforestnpa.gov.uk/document/damp-rot-and-insect-attack/\"], \"structure\": \"Narrow uninterrupted whiskers and staggered splits\", \"tones\": [\"382112\", \"72512d\", \"b28f5a\", \"ded1af\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"15119adc-a545-5a32-92ab-5c2ad4155e30\", \"warpFraction\": 0.148, \"widthCm\": 3.5}");
createNode bump2d -n "MaterialBastRagImpression";
	rename -uid "859D6F81-D948-85BC-D6D2-0EB6886AF4E1";
	setAttr ".bd" 0.210999995470047;
createNode shadingEngine -n "MaterialBastRagCasting";
	rename -uid "A0AC588F-5A46-5357-7F46-64A3B56334EC";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "2CFAB91E-AD45-8F35-780C-DA9B3BD7AEBB";
createNode polyCube -n "polyCube7";
	rename -uid "50914904-6441-AA5E-65EE-CDB5A17F20CC";
	setAttr ".w" 3.5;
	setAttr ".h" 0.77;
	setAttr ".d" 11.4;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel7";
	rename -uid "D4CF9EBB-1942-5E72-82B6-A5B07C00AAB3";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialBastRagRead";
	rename -uid "1CB0A483-864B-B978-B616-17A98E99D093";
	setAttr ".i1" -type "float3" 0.58567703 0.74279183 1 ;
createNode ramp -n "MaterialMapleLineBreadth";
	rename -uid "2954E0DF-0D48-59BB-6FFB-1D9DD8FD329B";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialMapleLineBreadthFrame";
	rename -uid "A9D469C3-E14A-BB6B-0404-17A9FF3940D4";
createNode ramp -n "MaterialMapleLineLength";
	rename -uid "11A03006-CA4B-095F-82D6-33A1A7299616";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialMapleLineLengthFrame";
	rename -uid "04216CE6-3342-1D1F-4A5E-0481F5C29DC1";
createNode noise -n "MaterialMapleLineColourCloud";
	rename -uid "E238E627-664D-4252-62BB-EEB616C52008";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMapleLineColourCloudMatrix";
	rename -uid "D217192F-504A-5ED7-6095-8893FBC2BF9F";
	setAttr ".re" -type "float2" 2 3 ;
	setAttr ".of" -type "float2" 0.80012512 0.25549316 ;
createNode noise -n "MaterialMapleLineVelour";
	rename -uid "37FD62A5-F54F-E2DA-E19E-57AB88353003";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialMapleLineVelourMatrix";
	rename -uid "F98D515A-B944-3F3C-4886-268803C496DC";
	setAttr ".re" -type "float2" 26 25 ;
	setAttr ".of" -type "float2" 0.2510376 0.32301331 ;
createNode noise -n "MaterialMapleLineFinalTooth";
	rename -uid "F069E667-8447-0603-70A0-16B2D7CC9E7D";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 1;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialMapleLineFinalToothMatrix";
	rename -uid "3AAFABEA-4144-1FB4-5DCC-6180429EE914";
	setAttr ".re" -type "float2" 1086 1313 ;
	setAttr ".of" -type "float2" 0.5446167 0.6728363 ;
createNode noise -n "MaterialMapleLineWoodRuns";
	rename -uid "2C959E79-7147-C0C7-34EB-888E58F99FD9";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMapleLineWoodRunsMatrix";
	rename -uid "7B3B7165-F244-1D06-A5FF-2EA5A8BFD0CB";
	setAttr ".re" -type "float2" 67 6 ;
	setAttr ".of" -type "float2" 0.4379425 0.18881226 ;
	setAttr ".r" 1;
createNode noise -n "MaterialMapleLineSkips";
	rename -uid "40EC2713-6447-0198-7891-498FEC5A1D3E";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialMapleLineSkipsMatrix";
	rename -uid "C41935A9-9645-DCBF-7E46-32AB813A87C0";
	setAttr ".re" -type "float2" 418 27 ;
	setAttr ".of" -type "float2" 0.57769775 0.85945129 ;
	setAttr ".r" 1;
createNode noise -n "MaterialMapleLineKnotRotation";
	rename -uid "8B50ACE6-EA4A-C03E-39C4-EBAAFCB0D459";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMapleLineKnotRotationMatrix";
	rename -uid "6BAA320A-8D4F-E1F1-267C-A3B76CE47F14";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.083740234 0.91145325 ;
createNode plusMinusAverage -n "MaterialMapleLineVerticalWander";
	rename -uid "4F0F9670-6449-3BFE-01A0-92861F9ED01E";
	setAttr -s 4 ".i1[3]"  -0.065520003;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMapleLineVerticalWander0";
	rename -uid "334402B6-714D-B310-9919-E6AC36F9E2CB";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineVerticalWander1";
	rename -uid "B9CE1464-1542-24ED-954F-D5878B7EDC2B";
	setAttr ".i2" 0.11592000000000001;
createNode multDL -n "MaterialMapleLineVerticalWander2";
	rename -uid "E4A72BCD-EE4A-8D4A-4FA3-FAA4B1DFA459";
	setAttr ".i2" 0.01512;
createNode plusMinusAverage -n "MaterialMapleLineCrossBreak";
	rename -uid "56048E36-C642-DCCD-63D7-149D0747F78F";
	setAttr -s 4 ".i1[3]"  -0.04284;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMapleLineCrossBreak0";
	rename -uid "8EF2C0AC-1443-E171-9714-B3AA8610278B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineCrossBreak1";
	rename -uid "8B24F041-E44E-FA1D-11A1-1AAB47482ABE";
	setAttr ".i2" 0.07434;
createNode multDL -n "MaterialMapleLineCrossBreak2";
	rename -uid "FB94F2FF-9340-B178-6973-5C92BC60824B";
	setAttr ".i2" 0.01134;
createNode clamp -n "MaterialMapleLineEarlywoodLimit";
	rename -uid "E92BB030-1A4C-24E2-20B7-D2BCB758A45C";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLineEarlywood";
	rename -uid "7C42A529-F342-4909-6FD4-F7A3D3556095";
	setAttr ".in" 2;
	setAttr -s 172 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.011474189348518848;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.015786940231919289;
	setAttr ".cel[2].ec" -type "float3" 0.68518406 0.68518406 0.68518406 ;
	setAttr ".cel[3].ep" 0.017411224544048309;
	setAttr ".cel[3].ec" -type "float3" 0.91357875 0.91357875 0.91357875 ;
	setAttr ".cel[4].ep" 0.019315555691719055;
	setAttr ".cel[4].ec" -type "float3" 0.58469039 0.58469039 0.58469039 ;
	setAttr ".cel[5].ep" 0.023964365944266319;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.038283057510852814;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.04241601750254631;
	setAttr ".cel[7].ec" -type "float3" 0.7081883 0.7081883 0.7081883 ;
	setAttr ".cel[8].ep" 0.043972589075565338;
	setAttr ".cel[8].ec" -type "float3" 0.94425106 0.94425106 0.94425106 ;
	setAttr ".cel[9].ep" 0.045797530561685562;
	setAttr ".cel[9].ec" -type "float3" 0.6043207 0.6043207 0.6043207 ;
	setAttr ".cel[10].ep" 0.050252538174390793;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.069822043180465698;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.072990000247955322;
	setAttr ".cel[12].ec" -type "float3" 0.68906325 0.68906325 0.68906325 ;
	setAttr ".cel[13].ep" 0.074183128774166107;
	setAttr ".cel[13].ec" -type "float3" 0.91875094 0.91875094 0.91875094 ;
	setAttr ".cel[14].ep" 0.075581967830657959;
	setAttr ".cel[14].ec" -type "float3" 0.5880006 0.5880006 0.5880006 ;
	setAttr ".cel[15].ep" 0.078996777534484863;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.096105419099330902;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.099439963698387146;
	setAttr ".cel[17].ec" -type "float3" 0.66260952 0.66260952 0.66260952 ;
	setAttr ".cel[18].ep" 0.10069583356380463;
	setAttr ".cel[18].ec" -type "float3" 0.8834793 0.8834793 0.8834793 ;
	setAttr ".cel[19].ep" 0.10216823220252991;
	setAttr ".cel[19].ec" -type "float3" 0.56542677 0.56542677 0.56542677 ;
	setAttr ".cel[20].ep" 0.10576261579990387;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.12255793064832687;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.12715847790241241;
	setAttr ".cel[22].ec" -type "float3" 0.59324092 0.59324092 0.59324092 ;
	setAttr ".cel[23].ep" 0.12889115512371063;
	setAttr ".cel[23].ec" -type "float3" 0.79098791 0.79098791 0.79098791 ;
	setAttr ".cel[24].ep" 0.13092257082462311;
	setAttr ".cel[24].ec" -type "float3" 0.50623226 0.50623226 0.50623226 ;
	setAttr ".cel[25].ep" 0.13588160276412964;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.15350143611431122;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.15718665719032288;
	setAttr ".cel[27].ec" -type "float3" 0.52993184 0.52993184 0.52993184 ;
	setAttr ".cel[28].ep" 0.15857459604740143;
	setAttr ".cel[28].ec" -type "float3" 0.70657575 0.70657575 0.70657575 ;
	setAttr ".cel[29].ep" 0.16020183265209198;
	setAttr ".cel[29].ec" -type "float3" 0.45220849 0.45220849 0.45220849 ;
	setAttr ".cel[30].ep" 0.16417419910430908;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.18199655413627625;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.18532943725585938;
	setAttr ".cel[32].ec" -type "float3" 0.72700727 0.72700727 0.72700727 ;
	setAttr ".cel[33].ep" 0.18658468127250671;
	setAttr ".cel[33].ec" -type "float3" 0.96934307 0.96934307 0.96934307 ;
	setAttr ".cel[34].ep" 0.1880563497543335;
	setAttr ".cel[34].ec" -type "float3" 0.62037957 0.62037957 0.62037957 ;
	setAttr ".cel[35].ep" 0.19164896011352539;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.21250596642494202;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.21605090796947479;
	setAttr ".cel[37].ec" -type "float3" 0.5933311 0.5933311 0.5933311 ;
	setAttr ".cel[38].ep" 0.21738600730895996;
	setAttr ".cel[38].ec" -type "float3" 0.79110807 0.79110807 0.79110807 ;
	setAttr ".cel[39].ep" 0.21895131468772888;
	setAttr ".cel[39].ec" -type "float3" 0.50630915 0.50630915 0.50630915 ;
	setAttr ".cel[40].ep" 0.22277247905731201;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.24951387941837311;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.25250518321990967;
	setAttr ".cel[42].ec" -type "float3" 0.72101271 0.72101271 0.72101271 ;
	setAttr ".cel[43].ep" 0.25363177061080933;
	setAttr ".cel[43].ec" -type "float3" 0.96135026 0.96135026 0.96135026 ;
	setAttr ".cel[44].ep" 0.25495257973670959;
	setAttr ".cel[44].ec" -type "float3" 0.61526418 0.61526418 0.61526418 ;
	setAttr ".cel[45].ep" 0.25817698240280151;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.27380907535552979;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.27739596366882324;
	setAttr ".cel[47].ec" -type "float3" 0.60533488 0.60533488 0.60533488 ;
	setAttr ".cel[48].ep" 0.27874687314033508;
	setAttr ".cel[48].ec" -type "float3" 0.80711311 0.80711311 0.80711311 ;
	setAttr ".cel[49].ep" 0.28033068776130676;
	setAttr ".cel[49].ec" -type "float3" 0.51655239 0.51655239 0.51655239 ;
	setAttr ".cel[50].ep" 0.28419706225395203;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.30650535225868225;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.31084951758384705;
	setAttr ".cel[52].ec" -type "float3" 0.54773623 0.54773623 0.54773623 ;
	setAttr ".cel[53].ep" 0.31248566508293152;
	setAttr ".cel[53].ec" -type "float3" 0.73031497 0.73031497 0.73031497 ;
	setAttr ".cel[54].ep" 0.31440386176109314;
	setAttr ".cel[54].ec" -type "float3" 0.46740159 0.46740159 0.46740159 ;
	setAttr ".cel[55].ep" 0.31908658146858215;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.33148524165153503;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.3356190025806427;
	setAttr ".cel[57].ec" -type "float3" 0.60901612 0.60901612 0.60901612 ;
	setAttr ".cel[58].ep" 0.3371758759021759;
	setAttr ".cel[58].ec" -type "float3" 0.81202143 0.81202143 0.81202143 ;
	setAttr ".cel[59].ep" 0.33900117874145508;
	setAttr ".cel[59].ec" -type "float3" 0.51969373 0.51969373 0.51969373 ;
	setAttr ".cel[60].ep" 0.34345707297325134;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.36399227380752563;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.367714524269104;
	setAttr ".cel[62].ec" -type "float3" 0.59378189 0.59378189 0.59378189 ;
	setAttr ".cel[63].ep" 0.3691163957118988;
	setAttr ".cel[63].ec" -type "float3" 0.79170918 0.79170918 0.79170918 ;
	setAttr ".cel[64].ep" 0.3707599937915802;
	setAttr ".cel[64].ec" -type "float3" 0.5066939 0.5066939 0.5066939 ;
	setAttr ".cel[65].ep" 0.37477225065231323;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.38854402303695679;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.39203718304634094;
	setAttr ".cel[67].ec" -type "float3" 0.64702672 0.64702672 0.64702672 ;
	setAttr ".cel[68].ep" 0.39335280656814575;
	setAttr ".cel[68].ec" -type "float3" 0.86270231 0.86270231 0.86270231 ;
	setAttr ".cel[69].ep" 0.39489525556564331;
	setAttr ".cel[69].ec" -type "float3" 0.55212951 0.55212951 0.55212951 ;
	setAttr ".cel[70].ep" 0.39866062998771667;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.42171415686607361;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.42549756169319153;
	setAttr ".cel[72].ec" -type "float3" 0.58565331 0.58565331 0.58565331 ;
	setAttr ".cel[73].ep" 0.42692247033119202;
	setAttr ".cel[73].ec" -type "float3" 0.78087103 0.78087103 0.78087103 ;
	setAttr ".cel[74].ep" 0.42859306931495667;
	setAttr ".cel[74].ec" -type "float3" 0.49975747 0.49975747 0.49975747 ;
	setAttr ".cel[75].ep" 0.43267127871513367;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.45491600036621094;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.45935279130935669;
	setAttr ".cel[77].ec" -type "float3" 0.70658106 0.70658106 0.70658106 ;
	setAttr ".cel[78].ep" 0.46102377772331238;
	setAttr ".cel[78].ec" -type "float3" 0.94210809 0.94210809 0.94210809 ;
	setAttr ".cel[79].ep" 0.4629828929901123;
	setAttr ".cel[79].ec" -type "float3" 0.60294914 0.60294914 0.60294914 ;
	setAttr ".cel[80].ep" 0.46776539087295532;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.48278996348381042;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.4861207902431488;
	setAttr ".cel[82].ec" -type "float3" 0.71712953 0.71712953 0.71712953 ;
	setAttr ".cel[83].ep" 0.48737525939941406;
	setAttr ".cel[83].ec" -type "float3" 0.9561727 0.9561727 0.9561727 ;
	setAttr ".cel[84].ep" 0.48884600400924683;
	setAttr ".cel[84].ec" -type "float3" 0.61195052 0.61195052 0.61195052 ;
	setAttr ".cel[85].ep" 0.49243637919425964;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.50853341817855835;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.51203888654708862;
	setAttr ".cel[87].ec" -type "float3" 0.57995373 0.57995373 0.57995373 ;
	setAttr ".cel[88].ep" 0.51335906982421875;
	setAttr ".cel[88].ec" -type "float3" 0.77327162 0.77327162 0.77327162 ;
	setAttr ".cel[89].ep" 0.51490694284439087;
	setAttr ".cel[89].ec" -type "float3" 0.49489385 0.49489385 0.49489385 ;
	setAttr ".cel[90].ep" 0.51868546009063721;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.54135864973068237;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.5446169376373291;
	setAttr ".cel[92].ec" -type "float3" 0.56310236 0.56310236 0.56310236 ;
	setAttr ".cel[93].ep" 0.54584407806396484;
	setAttr ".cel[93].ec" -type "float3" 0.75080311 0.75080311 0.75080311 ;
	setAttr ".cel[94].ep" 0.54728281497955322;
	setAttr ".cel[94].ec" -type "float3" 0.48051399 0.48051399 0.48051399 ;
	setAttr ".cel[95].ep" 0.55079495906829834;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.56756609678268433;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.57208603620529175;
	setAttr ".cel[97].ec" -type "float3" 0.61996591 0.61996591 0.61996591 ;
	setAttr ".cel[98].ep" 0.5737883448600769;
	setAttr ".cel[98].ec" -type "float3" 0.82662117 0.82662117 0.82662117 ;
	setAttr ".cel[99].ep" 0.57578414678573608;
	setAttr ".cel[99].ec" -type "float3" 0.52903754 0.52903754 0.52903754 ;
	setAttr ".cel[100].ep" 0.58065623044967651;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.60032486915588379;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.60440349578857422;
	setAttr ".cel[102].ec" -type "float3" 0.5517869 0.5517869 0.5517869 ;
	setAttr ".cel[103].ep" 0.60593956708908081;
	setAttr ".cel[103].ec" -type "float3" 0.73571587 0.73571587 0.73571587 ;
	setAttr ".cel[104].ep" 0.60774052143096924;
	setAttr ".cel[104].ec" -type "float3" 0.47085816 0.47085816 0.47085816 ;
	setAttr ".cel[105].ep" 0.61213701963424683;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.62858247756958008;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.63280338048934937;
	setAttr ".cel[107].ec" -type "float3" 0.5761013 0.5761013 0.5761013 ;
	setAttr ".cel[108].ep" 0.63439309597015381;
	setAttr ".cel[108].ec" -type "float3" 0.76813501 0.76813501 0.76813501 ;
	setAttr ".cel[109].ep" 0.6362568736076355;
	setAttr ".cel[109].ec" -type "float3" 0.49160641 0.49160641 0.49160641 ;
	setAttr ".cel[110].ep" 0.64080667495727539;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.65519416332244873;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.65938162803649902;
	setAttr ".cel[112].ec" -type "float3" 0.64899284 0.64899284 0.64899284 ;
	setAttr ".cel[113].ep" 0.66095870733261108;
	setAttr ".cel[113].ec" -type "float3" 0.86532378 0.86532378 0.86532378 ;
	setAttr ".cel[114].ep" 0.66280770301818848;
	setAttr ".cel[114].ec" -type "float3" 0.5538072 0.5538072 0.5538072 ;
	setAttr ".cel[115].ep" 0.66732144355773926;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.68986994028091431;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.69395053386688232;
	setAttr ".cel[117].ec" -type "float3" 0.62133205 0.62133205 0.62133205 ;
	setAttr ".cel[118].ep" 0.695487380027771;
	setAttr ".cel[118].ec" -type "float3" 0.82844275 0.82844275 0.82844275 ;
	setAttr ".cel[119].ep" 0.69728922843933105;
	setAttr ".cel[119].ec" -type "float3" 0.53020334 0.53020334 0.53020334 ;
	setAttr ".cel[120].ep" 0.70168781280517578;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 0.71603697538375854;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[122].ep" 0.72043943405151367;
	setAttr ".cel[122].ec" -type "float3" 0.56955385 0.56955385 0.56955385 ;
	setAttr ".cel[123].ep" 0.72209751605987549;
	setAttr ".cel[123].ec" -type "float3" 0.75940514 0.75940514 0.75940514 ;
	setAttr ".cel[124].ep" 0.72404152154922485;
	setAttr ".cel[124].ec" -type "float3" 0.48601928 0.48601928 0.48601928 ;
	setAttr ".cel[125].ep" 0.72878706455230713;
	setAttr ".cel[125].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[126].ep" 0.7433927059173584;
	setAttr ".cel[126].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[127].ep" 0.74665230512619019;
	setAttr ".cel[127].ec" -type "float3" 0.71347463 0.71347463 0.71347463 ;
	setAttr ".cel[128].ep" 0.74787998199462891;
	setAttr ".cel[128].ec" -type "float3" 0.95129949 0.95129949 0.95129949 ;
	setAttr ".cel[129].ep" 0.74931925535202026;
	setAttr ".cel[129].ec" -type "float3" 0.6088317 0.6088317 0.6088317 ;
	setAttr ".cel[130].ep" 0.75283288955688477;
	setAttr ".cel[130].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[131].ep" 0.77912998199462891;
	setAttr ".cel[131].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[132].ep" 0.78264433145523071;
	setAttr ".cel[132].ec" -type "float3" 0.57317841 0.57317841 0.57317841 ;
	setAttr ".cel[133].ep" 0.78396791219711304;
	setAttr ".cel[133].ec" -type "float3" 0.76423788 0.76423788 0.76423788 ;
	setAttr ".cel[134].ep" 0.78551971912384033;
	setAttr ".cel[134].ec" -type "float3" 0.48911223 0.48911223 0.48911223 ;
	setAttr ".cel[135].ep" 0.78930789232254028;
	setAttr ".cel[135].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[136].ep" 0.80514931678771973;
	setAttr ".cel[136].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[137].ep" 0.80805712938308716;
	setAttr ".cel[137].ec" -type "float3" 0.53351313 0.53351313 0.53351313 ;
	setAttr ".cel[138].ep" 0.80915224552154541;
	setAttr ".cel[138].ec" -type "float3" 0.7113508 0.7113508 0.7113508 ;
	setAttr ".cel[139].ep" 0.81043624877929688;
	setAttr ".cel[139].ec" -type "float3" 0.45526451 0.45526451 0.45526451 ;
	setAttr ".cel[140].ep" 0.81357061862945557;
	setAttr ".cel[140].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[141].ep" 0.82739406824111938;
	setAttr ".cel[141].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[142].ep" 0.83208507299423218;
	setAttr ".cel[142].ec" -type "float3" 0.7221055 0.7221055 0.7221055 ;
	setAttr ".cel[143].ep" 0.83385187387466431;
	setAttr ".cel[143].ec" -type "float3" 0.9628073 0.9628073 0.9628073 ;
	setAttr ".cel[144].ep" 0.83592319488525391;
	setAttr ".cel[144].ec" -type "float3" 0.61619669 0.61619669 0.61619669 ;
	setAttr ".cel[145].ep" 0.84097981452941895;
	setAttr ".cel[145].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[146].ep" 0.8606904149055481;
	setAttr ".cel[146].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[147].ep" 0.86488372087478638;
	setAttr ".cel[147].ec" -type "float3" 0.68576157 0.68576157 0.68576157 ;
	setAttr ".cel[148].ep" 0.8664630651473999;
	setAttr ".cel[148].ec" -type "float3" 0.91434878 0.91434878 0.91434878 ;
	setAttr ".cel[149].ep" 0.86831462383270264;
	setAttr ".cel[149].ec" -type "float3" 0.5851832 0.5851832 0.5851832 ;
	setAttr ".cel[150].ep" 0.87283474206924438;
	setAttr ".cel[150].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[151].ep" 0.89632683992385864;
	setAttr ".cel[151].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[152].ep" 0.90036684274673462;
	setAttr ".cel[152].ec" -type "float3" 0.54870588 0.54870588 0.54870588 ;
	setAttr ".cel[153].ep" 0.90188843011856079;
	setAttr ".cel[153].ec" -type "float3" 0.73160785 0.73160785 0.73160785 ;
	setAttr ".cel[154].ep" 0.90367227792739868;
	setAttr ".cel[154].ec" -type "float3" 0.46822903 0.46822903 0.46822903 ;
	setAttr ".cel[155].ep" 0.90802711248397827;
	setAttr ".cel[155].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[156].ep" 0.9180559515953064;
	setAttr ".cel[156].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[157].ep" 0.92178797721862793;
	setAttr ".cel[157].ec" -type "float3" 0.5734725 0.5734725 0.5734725 ;
	setAttr ".cel[158].ep" 0.92319351434707642;
	setAttr ".cel[158].ec" -type "float3" 0.76463002 0.76463002 0.76463002 ;
	setAttr ".cel[159].ep" 0.92484140396118164;
	setAttr ".cel[159].ec" -type "float3" 0.48936322 0.48936322 0.48936322 ;
	setAttr ".cel[160].ep" 0.9288642406463623;
	setAttr ".cel[160].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[161].ep" 0.94682598114013672;
	setAttr ".cel[161].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[162].ep" 0.95004862546920776;
	setAttr ".cel[162].ec" -type "float3" 0.63347912 0.63347912 0.63347912 ;
	setAttr ".cel[163].ep" 0.95126235485076904;
	setAttr ".cel[163].ec" -type "float3" 0.84463888 0.84463888 0.84463888 ;
	setAttr ".cel[164].ep" 0.95268535614013672;
	setAttr ".cel[164].ec" -type "float3" 0.54056889 0.54056889 0.54056889 ;
	setAttr ".cel[165].ep" 0.95615911483764648;
	setAttr ".cel[165].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[166].ep" 0.97814488410949707;
	setAttr ".cel[166].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[167].ep" 0.98145133256912231;
	setAttr ".cel[167].ec" -type "float3" 0.56288993 0.56288993 0.56288993 ;
	setAttr ".cel[168].ep" 0.98269665241241455;
	setAttr ".cel[168].ec" -type "float3" 0.75051987 0.75051987 0.75051987 ;
	setAttr ".cel[169].ep" 0.98415660858154297;
	setAttr ".cel[169].ec" -type "float3" 0.48033273 0.48033273 0.48033273 ;
	setAttr ".cel[170].ep" 0.98772072792053223;
	setAttr ".cel[170].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[171].ep" 1;
	setAttr ".cel[171].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialMapleLineSoftPatchX";
	rename -uid "5F6C3D9A-B443-C1D5-C752-439886B1F102";
	setAttr -s 3 ".i1[2]"  -0.67820007;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineSoftPatchX0";
	rename -uid "9DEBE7E7-2A44-477D-605F-C39110B4EA1B";
	setAttr ".i2" 1.3331302602085218;
createNode multDL -n "MaterialMapleLineSoftPatchX1";
	rename -uid "691634B1-5E43-A343-1694-27AB8CF1B833";
	setAttr ".i2" 0.023269875249711348;
createNode plusMinusAverage -n "MaterialMapleLineSoftPatchY";
	rename -uid "C24184D0-7749-319F-98D1-A1B1A0F024F6";
	setAttr -s 3 ".i1[2]"  -0.56459498;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineSoftPatchY0";
	rename -uid "722D4485-0D44-4E2C-C615-918716C09B9D";
	setAttr ".i2" -0.020060237284233923;
createNode multDL -n "MaterialMapleLineSoftPatchY1";
	rename -uid "04FFBCAB-F14F-3C1D-31E4-8691A69C7330";
	setAttr ".i2" 1.1492502243176912;
createNode multDL -n "MaterialMapleLineSoftPatchUU";
	rename -uid "066FA334-3D45-54FD-DB8D-6CA848E20189";
createNode multDL -n "MaterialMapleLineSoftPatchVV";
	rename -uid "5726C4F3-0C4E-DC13-016A-B9AEC22E94B0";
createNode plusMinusAverage -n "MaterialMapleLineSoftPatchRadius";
	rename -uid "D3D947A8-D94E-06A9-6AA4-36B2213CE6D4";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineSoftPatchRadius0";
	rename -uid "A6ABE8A0-F549-0D5F-F8D9-0682C35587D5";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineSoftPatchRadius1";
	rename -uid "A86CD334-F142-B7F0-111D-8287E9DDA259";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialMapleLineBoundary";
	rename -uid "C1526E65-1F4A-B466-A16E-58BD951D7A90";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMapleLineBoundary0";
	rename -uid "8BFD7EEE-1F4C-723D-668A-6486A6CCCA6C";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialMapleLineBoundary1";
	rename -uid "912DBB9F-094F-C676-FCFD-A393C89D384E";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialMapleLineBoundary2";
	rename -uid "F70431EC-0046-8015-5412-89804BC56D1F";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialMapleLineDisintegratedLimit";
	rename -uid "8AFFA320-9542-2B9C-28E7-2D84FB55207A";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLineDisintegrated";
	rename -uid "C3E19A8C-1146-369E-910A-A893521CB2A6";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialMapleLineCarpentry";
	rename -uid "B5A39499-754B-D709-7FE2-739EC89B7014";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMapleLineCarpentry0";
	rename -uid "46DF4E30-C14C-738B-892C-1197C64C2BDC";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialMapleLineCarpentry1";
	rename -uid "97BB1103-FA43-2785-ECCA-AB87AE982B25";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialMapleLineCarpentry2";
	rename -uid "A2E76403-4946-90BD-84F4-54B932402A89";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialMapleLineCarpentry3";
	rename -uid "68F0322A-0C4E-266F-8749-F7B3C76AB0B7";
	setAttr ".i2" 0.17;
createNode noise -n "MaterialMapleLineTide";
	rename -uid "CAB118B6-2843-9FDE-7FE1-7693BF945454";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialMapleLineTideMatrix";
	rename -uid "D561265F-794E-4261-F450-A3853AE5739E";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.17593384 0.60479736 ;
createNode plusMinusAverage -n "MaterialMapleLineIsolines";
	rename -uid "D7405AFB-4243-C79A-4A2C-549C5655295A";
	setAttr -s 4 ".i1[3]"  -0.15000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMapleLineIsolines0";
	rename -uid "36720092-6440-E236-87AE-D9A87C537DE1";
	setAttr ".i2" 0.39;
createNode multDL -n "MaterialMapleLineIsolines1";
	rename -uid "3A775184-914A-FFCE-4461-0BA489043928";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialMapleLineIsolines2";
	rename -uid "85A3ACA1-A948-7616-B1CF-6BA791E46A9D";
	setAttr ".i2" 0.11;
createNode clamp -n "MaterialMapleLineBloomALimit";
	rename -uid "B0F4D3E3-054C-34CF-298E-D489B4A61B55";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLineBloomA";
	rename -uid "AE88B353-0C4D-8AD3-3736-73896E8F28F2";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.33899998664855957;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.38100001215934753;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialMapleLineBloomBLimit";
	rename -uid "227C7DF6-C648-0F38-38C8-DC986F9C4FAE";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLineBloomB";
	rename -uid "C2343F6F-0347-88D2-CFAA-58A186A009A1";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.51488000154495239;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.52999997138977051;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.5451200008392334;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialMapleLineBloomCLimit";
	rename -uid "0D2D7EA6-7545-6563-B48A-CD8AD03D26C1";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLineBloomC";
	rename -uid "C3B50227-E842-FA2A-75A3-AE947B7F3E61";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.63677000999450684;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.64999997615814209;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.66323000192642212;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode max -n "MaterialMapleLineBoundaries";
	rename -uid "A02BF24E-7F41-5294-0BF2-329FCD60ECAD";
	setAttr -s 3 ".i";
	setAttr -s 3 ".i";
createNode clamp -n "MaterialMapleLinePallorLimit";
	rename -uid "F486F009-D347-13F0-2D62-5A850955D819";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLinePallor";
	rename -uid "3036CC95-D54F-D2EB-BBAC-8C9BE0D1842F";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.38400000333786011;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.5130000114440918;
	setAttr ".cel[3].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[4].ep" 0.56000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[5].ep" 0.64999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[6].ep" 0.68999999761581421;
	setAttr ".cel[6].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
createNode plusMinusAverage -n "MaterialMapleLineMark";
	rename -uid "4D7CE241-0341-EE5F-519D-6DA965239937";
	setAttr -s 5 ".i1[4]"  0.121;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMapleLineMark0";
	rename -uid "7A6E9D9A-C544-9E17-2F77-9589DFC4CB55";
	setAttr ".i2" 0.69;
createNode multDL -n "MaterialMapleLineMark1";
	rename -uid "5A629B3D-2345-D346-1B3F-259C4F24531F";
	setAttr ".i2" 0.12;
createNode multDL -n "MaterialMapleLineMark2";
	rename -uid "063E3FFE-EE4B-FC04-0EB3-E8BD4CF168FC";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialMapleLineMark3";
	rename -uid "7403F421-724B-7A88-9BEF-CA9D3C4C9733";
	setAttr ".i2" -0.64;
createNode plusMinusAverage -n "MaterialMapleLineProud";
	rename -uid "BBA56C1C-5943-7F8B-48CB-49A0CDB8C3EE";
	setAttr -s 5 ".i1[4]"  0.11;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialMapleLineProud0";
	rename -uid "11D552B7-EE45-46BC-1BFC-DCBFB5C8405E";
	setAttr ".i2" 0.68;
createNode multDL -n "MaterialMapleLineProud1";
	rename -uid "6C193776-6B4C-F805-66D0-57B8E2AE6CC3";
	setAttr ".i2" 0.11;
createNode multDL -n "MaterialMapleLineProud2";
	rename -uid "F1E24FEC-8A46-2517-0131-0BAF1F0A76F9";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialMapleLineProud3";
	rename -uid "66F63D4B-CE45-768C-F886-518F45F93FD6";
	setAttr ".i2" -0.03;
createNode plusMinusAverage -n "MaterialMapleLineZoneSheen";
	rename -uid "06B94ABF-6D40-88EE-B33B-CB8A922D6E2E";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialMapleLineZoneSheen0";
	rename -uid "ECA0A0C3-3B48-CCC1-A1AF-8995BFFCD2E6";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialMapleLineZoneSheen1";
	rename -uid "09A442A0-434F-A4A0-166F-6E82722D0E33";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialMapleLineZoneSheen2";
	rename -uid "1C3B6E4C-A547-CFB5-4FBD-A690CEA03CFA";
	setAttr ".i2" 0.26;
createNode plusMinusAverage -n "MaterialMapleLineOldBoard";
	rename -uid "5133BEB4-E64A-3203-52E7-BF8B2133911E";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialMapleLineOldBoard0";
	rename -uid "AEECF539-C54E-764A-5463-D2AD41F23C05";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialMapleLineFibres";
	rename -uid "AD5B28DD-2642-FBA9-AFA3-2C8E0941D70C";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineFibres0";
	rename -uid "79AFF01E-3F4B-533A-2D32-489AA8F94E02";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialMapleLineFibres1";
	rename -uid "345F3EFD-7C47-4086-AD9A-62B954D376E9";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialMapleLineStainDifference";
	rename -uid "8C87EE58-B846-945D-D168-76B08C02964B";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineStainDifference0";
	rename -uid "65766A8C-A240-0C48-3F9F-5E9EA315DB2D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineStainDifference1";
	rename -uid "2D3ED59F-E34A-1BA4-D0A1-A79FC6ADC68F";
	setAttr ".i2" -1;
createNode multDL -n "MaterialMapleLineStainAmount";
	rename -uid "83645847-0849-7E4C-294E-CEA082A7BADF";
createNode plusMinusAverage -n "MaterialMapleLineStain";
	rename -uid "3F39133F-6249-0C51-ECEC-1D9206089EB2";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineStain0";
	rename -uid "54968143-D848-4FAD-2F3B-F182C6DC82D7";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineStain1";
	rename -uid "9168F930-6945-9CF9-B2B7-C6B2B170C967";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialMapleLineFibrousDamageDifference";
	rename -uid "3FFEEBAD-7440-CF7F-8C75-2F9AA4BC40CB";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineFibrousDamageDifference0";
	rename -uid "CDED5259-1F44-1D4E-D44F-218854CC2A49";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineFibrousDamageDifference1";
	rename -uid "8B1CF182-2647-28F8-5D1F-7AA6DB7DB030";
	setAttr ".i2" -1;
createNode multDL -n "MaterialMapleLineFibrousDamageAmount";
	rename -uid "58D9EE73-E34E-1815-CA90-7890C52C324F";
createNode plusMinusAverage -n "MaterialMapleLineFibrousDamage";
	rename -uid "F7285B7F-EA4E-5A4C-50A0-4DB4877B6DC8";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineFibrousDamage0";
	rename -uid "F901AAA9-D24D-BF70-CBC6-D9A6291F30FA";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineFibrousDamage1";
	rename -uid "0B112BFB-D04B-4CC7-99A4-FA893F82334C";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialMapleLineLossOfFinishDifference";
	rename -uid "386185FA-BE49-85C2-2A88-348FF94D7EB1";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineLossOfFinishDifference0";
	rename -uid "59DBE77A-BE43-77E1-C6F7-16A08FB71603";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineLossOfFinishDifference1";
	rename -uid "02173FA1-5D45-9CDE-E0EC-CD978A1E81FF";
	setAttr ".i2" -1;
createNode multDL -n "MaterialMapleLineLossOfFinishAmount";
	rename -uid "96B91517-B24B-50E8-456A-68AF8F45EC75";
createNode plusMinusAverage -n "MaterialMapleLineLossOfFinish";
	rename -uid "E2A6DFC8-FD4E-E937-067E-268BE0B030BA";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialMapleLineLossOfFinish0";
	rename -uid "79113086-BC49-A72C-D83A-259E4D492218";
	setAttr ".i2" 1;
createNode multDL -n "MaterialMapleLineLossOfFinish1";
	rename -uid "2A952A33-3449-685B-CC9C-4D90518F4936";
	setAttr ".i2" 1;
createNode clamp -n "MaterialMapleLineColourInputLimit";
	rename -uid "99ABB5C2-D141-B8B5-5037-91A1FB7803B5";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialMapleLineReliefInputLimit";
	rename -uid "B7BDFDF9-2D48-C631-846F-9880C0118474";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialMapleLineFinishInputLimit";
	rename -uid "1EE98A01-0848-14DE-B404-ADA10A09403D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialMapleLineBody";
	rename -uid "37E1AA06-2445-BE9B-1C2D-5BB660E56A67";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.0097212177 0.0051815165 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.30498731 0.18116425 0.090841711 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.57112485 0.43415365 0.25818285 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.8796224 0.73791039 0.50288647 ;
createNode ramp -n "MaterialMapleLineFinish";
	rename -uid "0878327B-5349-C4E7-99D1-66915DF26098";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.64499998 0.64499998 0.64499998 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.45750001 0.45750001 0.45750001 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
createNode ramp -n "MaterialMapleLineFieldSection";
	rename -uid "C42BD70C-5640-96FA-18A9-DD8F562703F4";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialMapleLine";
	rename -uid "797C4281-2E40-2FCF-9334-56AAC014E858";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16.4 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22.2 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.028999999999999998 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 76 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 6.42 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.151 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4900000095367432;
	setAttr ".specular_anisotropy" 0.2370000034570694;
	setAttr ".subsurface" 0.13400000333786011;
	setAttr ".subsurface_scale" 0.046000000000000006;
	setAttr ".coat" 0.094999998807907104;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [16.4, 22.2, 0.028999999999999998], \"componentUuid\": \"60244fc9-af4a-54f1-941b-468e8dd14d8c\", \"composition\": \"Natural maple with dark mineral-like zone lines\", \"depthCm\": 0.028999999999999998, \"digest\": \"4204f12fed2daf00c28c1f3ce7dfcda30c6918f68d7e3d58591a49e139d9d365\", \"domain\": \"surfaceHeight\", \"evidence\": \"Black discontinuous lines between areas of pale and darker wood. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"Spalting\", \"fineMm\": 0.151, \"finish\": \"Fine dull polish preserving the colour changes\", \"heightCm\": 22.2, \"high\": 0.645, \"ior\": 1.49, \"key\": \"MapleLine\", \"largeMm\": 76, \"layerUuid\": \"a62d7e40-aa5a-5454-940b-28a1ef42a9a5\", \"liquid\": false, \"low\": 0.27, \"midMm\": 6.42, \"name\": \"Black-line maple, cut panel\", \"objectUuid\": \"a7bdbcf7-502a-526c-84ee-40b165df08d0\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Finely dressed broad face of an inlaid cabinet panel\", \"placementRules\": {\"opposite\": null, \"phase\": \"dressed\", \"pores\": \"unresolved\", \"position\": [0.5, 0.5, 0.75, 0.87], \"profile\": {\"angle\": 1, \"count\": 17, \"cut\": 0.021, \"warp\": 0.126}, \"seat\": \"76960832-b354-5050-87d2-a129148e8d7a\", \"side\": 1, \"support\": {\"asset\": \"Maple\", \"book\": \"Joiner\", \"digest\": \"740f295266e6d121e7b2f190c0b120dc6169fdbb09955eb8621c5f229e237c4b\", \"kind\": \"support\", \"uuid\": \"550efc7e-eb64-5c3e-81c6-f049af508010\"}}, \"process\": \"study_fungus_zone\", \"runs\": 17, \"settings\": {\"anisotropy\": 0.237, \"coat\": 0.095, \"subsurface\": 0.134, \"subsurfaceMm\": 0.46}, \"sources\": [\"https://www.wood-database.com/spalted-maple/\"], \"structure\": \"Curled islands and dark angular fronts\", \"tones\": [\"241910\", \"967655\", \"c7b08b\", \"f1dfbc\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"d10fa74c-391c-5586-b6d6-d64213314bbf\", \"warpFraction\": 0.126, \"widthCm\": 16.4}");
createNode bump2d -n "MaterialMapleLineImpression";
	rename -uid "E8AD83BC-F44C-0142-9EA3-6B91FE56AB4C";
	setAttr ".bd" 0.028999999165534973;
createNode shadingEngine -n "MaterialMapleLineCasting";
	rename -uid "2B321231-B242-F690-C959-A4AC077A2D1C";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "E520A730-B246-7DDD-4A4D-2283DC446A10";
createNode polyCube -n "polyCube8";
	rename -uid "EA967498-8645-314C-27CF-E09E7208D4CA";
	setAttr ".w" 16.4;
	setAttr ".h" 3.6079999999999997;
	setAttr ".d" 22.2;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel8";
	rename -uid "5A706A11-EF4B-78AD-3BC3-7D8182E2655C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialMapleLineRead";
	rename -uid "17D5ECD5-1345-CACC-1FBE-809651EFD794";
	setAttr ".i1" -type "float3" 0.49425507 0.43918598 1 ;
createNode ramp -n "MaterialSycamoreVeilBreadth";
	rename -uid "A92FC3A8-3240-5012-0E39-91A9507CE55C";
	setAttr ".t" 1;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSycamoreVeilBreadthFrame";
	rename -uid "26BF8F91-B14E-892D-76A0-DC99306C8BA8";
createNode ramp -n "MaterialSycamoreVeilLength";
	rename -uid "D7824718-DD42-EDDE-9B50-B699DBBF2693";
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 1;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "MaterialSycamoreVeilLengthFrame";
	rename -uid "A0FB77B4-E346-AA63-C5C7-A09D74CE1159";
createNode noise -n "MaterialSycamoreVeilColourCloud";
	rename -uid "D118EDB4-B44E-FB53-63CF-A69A14165604";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSycamoreVeilColourCloudMatrix";
	rename -uid "80EFA593-1748-35D0-8EB4-778A1F83717B";
	setAttr ".re" -type "float2" 2 3 ;
	setAttr ".of" -type "float2" 0.0036621094 0.68684387 ;
createNode noise -n "MaterialSycamoreVeilVelour";
	rename -uid "21FD5059-F148-5B55-69E6-CB9ABA6A280F";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".d" 0.8399999737739563;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSycamoreVeilVelourMatrix";
	rename -uid "42294089-0C47-5E2D-1AAB-A2A495512FDA";
	setAttr ".re" -type "float2" 29 33 ;
	setAttr ".of" -type "float2" 0.52923584 0.80433655 ;
createNode noise -n "MaterialSycamoreVeilFinalTooth";
	rename -uid "B0770579-964A-EE61-7D86-92A7FA82FD85";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 2;
	setAttr ".fq" 3;
	setAttr ".d" 0.77999997138977051;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSycamoreVeilFinalToothMatrix";
	rename -uid "CC2D121D-3F40-2954-C59D-3FAB5B729605";
	setAttr ".re" -type "float2" 165 233 ;
	setAttr ".of" -type "float2" 0.50949097 0.12332153 ;
createNode noise -n "MaterialSycamoreVeilWoodRuns";
	rename -uid "273FF401-FF4A-90A2-E608-2BA98CDC5433";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSycamoreVeilWoodRunsMatrix";
	rename -uid "214BB75E-1546-207D-ADD8-C3A625EE54BC";
	setAttr ".re" -type "float2" 75 8 ;
	setAttr ".of" -type "float2" 0.018264771 0.13587952 ;
	setAttr ".r" -5;
createNode noise -n "MaterialSycamoreVeilSkips";
	rename -uid "1FAFA55E-234B-DCB9-1FFE-5F85C8389CB0";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 2;
	setAttr ".d" 0.68000000715255737;
	setAttr ".sp" 0.25999999046325684;
	setAttr ".sr" 0.61000001430511475;
	setAttr ".rn" 0.99000000953674316;
createNode place2dTexture -n "MaterialSycamoreVeilSkipsMatrix";
	rename -uid "3A160EF4-EA4D-03E2-565B-A0948A015D3C";
	setAttr ".re" -type "float2" 95 7 ;
	setAttr ".of" -type "float2" 0.057159424 0.23104858 ;
	setAttr ".r" -5;
createNode noise -n "MaterialSycamoreVeilKnotRotation";
	rename -uid "E6F6F51D-B94B-B357-F626-7AB20D767858";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSycamoreVeilKnotRotationMatrix";
	rename -uid "F71A6C2F-A640-799D-C063-1283769CE4CC";
	setAttr ".re" -type "float2" 3 2 ;
	setAttr ".of" -type "float2" 0.48820496 0.63572693 ;
createNode plusMinusAverage -n "MaterialSycamoreVeilVerticalWander";
	rename -uid "7A281389-DB44-3615-4997-66B9A3F066BB";
	setAttr -s 4 ".i1[3]"  -0.082680002;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSycamoreVeilVerticalWander0";
	rename -uid "73333CF3-AB4D-7024-0203-58BBDC215E20";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilVerticalWander1";
	rename -uid "0D8E6CAE-194E-47DA-D3EA-FA8ED04C7732";
	setAttr ".i2" 0.14628000000000002;
createNode multDL -n "MaterialSycamoreVeilVerticalWander2";
	rename -uid "82B12851-8F41-C421-9E28-A5B5806EA215";
	setAttr ".i2" 0.01908;
createNode plusMinusAverage -n "MaterialSycamoreVeilCrossBreak";
	rename -uid "CD7C729F-0640-58FE-B14C-B6A8B7A9F2D7";
	setAttr -s 4 ".i1[3]"  -0.054060001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSycamoreVeilCrossBreak0";
	rename -uid "24D8CD49-7948-53F8-3995-3C8FCB9C230D";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilCrossBreak1";
	rename -uid "4BE348B2-B749-A838-BEA7-799FD17B1A86";
	setAttr ".i2" 0.093809999999999991;
createNode multDL -n "MaterialSycamoreVeilCrossBreak2";
	rename -uid "610BD2B7-9A43-B38F-D364-3390F3BD2201";
	setAttr ".i2" 0.01431;
createNode clamp -n "MaterialSycamoreVeilEarlywoodLimit";
	rename -uid "7076FA9F-1843-AE05-C179-E7ADAC27C3B7";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilEarlywood";
	rename -uid "C878FDE6-EB4A-776B-7183-0594F2A44ADA";
	setAttr ".in" 2;
	setAttr -s 122 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[1].ep" 0.015275205485522747;
	setAttr ".cel[1].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[2].ep" 0.020113389939069748;
	setAttr ".cel[2].ec" -type "float3" 0.60040349 0.60040349 0.60040349 ;
	setAttr ".cel[3].ep" 0.021935563534498215;
	setAttr ".cel[3].ec" -type "float3" 0.800538 0.800538 0.800538 ;
	setAttr ".cel[4].ep" 0.024071905761957169;
	setAttr ".cel[4].ec" -type "float3" 0.5123443 0.5123443 0.5123443 ;
	setAttr ".cel[5].ep" 0.02928709052503109;
	setAttr ".cel[5].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[6].ep" 0.051550507545471191;
	setAttr ".cel[6].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[7].ep" 0.057889048010110855;
	setAttr ".cel[7].ec" -type "float3" 0.69638884 0.69638884 0.69638884 ;
	setAttr ".cel[8].ep" 0.060276292264461517;
	setAttr ".cel[8].ec" -type "float3" 0.92851841 0.92851841 0.92851841 ;
	setAttr ".cel[9].ep" 0.063075125217437744;
	setAttr ".cel[9].ec" -type "float3" 0.59425181 0.59425181 0.59425181 ;
	setAttr ".cel[10].ep" 0.069907583296298981;
	setAttr ".cel[10].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[11].ep" 0.097706548869609833;
	setAttr ".cel[11].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[12].ep" 0.10327776521444321;
	setAttr ".cel[12].ec" -type "float3" 0.51557434 0.51557434 0.51557434 ;
	setAttr ".cel[13].ep" 0.10537601262331009;
	setAttr ".cel[13].ec" -type "float3" 0.68743247 0.68743247 0.68743247 ;
	setAttr ".cel[14].ep" 0.1078360304236412;
	setAttr ".cel[14].ec" -type "float3" 0.43995678 0.43995678 0.43995678 ;
	setAttr ".cel[15].ep" 0.11384136974811554;
	setAttr ".cel[15].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[16].ep" 0.13951529562473297;
	setAttr ".cel[16].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[17].ep" 0.14632664620876312;
	setAttr ".cel[17].ec" -type "float3" 0.60304898 0.60304898 0.60304898 ;
	setAttr ".cel[18].ep" 0.14889195561408997;
	setAttr ".cel[18].ec" -type "float3" 0.80406529 0.80406529 0.80406529 ;
	setAttr ".cel[19].ep" 0.15189957618713379;
	setAttr ".cel[19].ec" -type "float3" 0.51460177 0.51460177 0.51460177 ;
	setAttr ".cel[20].ep" 0.15924167633056641;
	setAttr ".cel[20].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[21].ep" 0.17904596030712128;
	setAttr ".cel[21].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[22].ep" 0.18358100950717926;
	setAttr ".cel[22].ec" -type "float3" 0.68620324 0.68620324 0.68620324 ;
	setAttr ".cel[23].ep" 0.18528902530670166;
	setAttr ".cel[23].ec" -type "float3" 0.91493762 0.91493762 0.91493762 ;
	setAttr ".cel[24].ep" 0.18729150295257568;
	setAttr ".cel[24].ec" -type "float3" 0.58556008 0.58556008 0.58556008 ;
	setAttr ".cel[25].ep" 0.19217994809150696;
	setAttr ".cel[25].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[26].ep" 0.22794896364212036;
	setAttr ".cel[26].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[27].ep" 0.2331310510635376;
	setAttr ".cel[27].ec" -type "float3" 0.60591018 0.60591018 0.60591018 ;
	setAttr ".cel[28].ep" 0.23508274555206299;
	setAttr ".cel[28].ec" -type "float3" 0.80788022 0.80788022 0.80788022 ;
	setAttr ".cel[29].ep" 0.23737093806266785;
	setAttr ".cel[29].ec" -type "float3" 0.51704335 0.51704335 0.51704335 ;
	setAttr ".cel[30].ep" 0.24295681715011597;
	setAttr ".cel[30].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[31].ep" 0.25870102643966675;
	setAttr ".cel[31].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[32].ep" 0.26523077487945557;
	setAttr ".cel[32].ec" -type "float3" 0.72358996 0.72358996 0.72358996 ;
	setAttr ".cel[33].ep" 0.2676900327205658;
	setAttr ".cel[33].ec" -type "float3" 0.96478665 0.96478665 0.96478665 ;
	setAttr ".cel[34].ep" 0.27057328820228577;
	setAttr ".cel[34].ec" -type "float3" 0.61746347 0.61746347 0.61746347 ;
	setAttr ".cel[35].ep" 0.27761185169219971;
	setAttr ".cel[35].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[36].ep" 0.30312329530715942;
	setAttr ".cel[36].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[37].ep" 0.30876091122627258;
	setAttr ".cel[37].ec" -type "float3" 0.68646365 0.68646365 0.68646365 ;
	setAttr ".cel[38].ep" 0.31088417768478394;
	setAttr ".cel[38].ec" -type "float3" 0.91528487 0.91528487 0.91528487 ;
	setAttr ".cel[39].ep" 0.31337350606918335;
	setAttr ".cel[39].ec" -type "float3" 0.58578229 0.58578229 0.58578229 ;
	setAttr ".cel[40].ep" 0.31945043802261353;
	setAttr ".cel[40].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[41].ep" 0.35079878568649292;
	setAttr ".cel[41].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[42].ep" 0.35749435424804688;
	setAttr ".cel[42].ec" -type "float3" 0.5787825 0.5787825 0.5787825 ;
	setAttr ".cel[43].ep" 0.36001604795455933;
	setAttr ".cel[43].ec" -type "float3" 0.77171004 0.77171004 0.77171004 ;
	setAttr ".cel[44].ep" 0.36297252774238586;
	setAttr ".cel[44].ec" -type "float3" 0.49389443 0.49389443 0.49389443 ;
	setAttr ".cel[45].ep" 0.37018981575965881;
	setAttr ".cel[45].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[46].ep" 0.38402751088142395;
	setAttr ".cel[46].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[47].ep" 0.38937947154045105;
	setAttr ".cel[47].ec" -type "float3" 0.60302055 0.60302055 0.60302055 ;
	setAttr ".cel[48].ep" 0.39139515161514282;
	setAttr ".cel[48].ec" -type "float3" 0.80402738 0.80402738 0.80402738 ;
	setAttr ".cel[49].ep" 0.39375835657119751;
	setAttr ".cel[49].ec" -type "float3" 0.51457751 0.51457751 0.51457751 ;
	setAttr ".cel[50].ep" 0.39952737092971802;
	setAttr ".cel[50].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[51].ep" 0.42433109879493713;
	setAttr ".cel[51].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[52].ep" 0.42958781123161316;
	setAttr ".cel[52].ec" -type "float3" 0.61820948 0.61820948 0.61820948 ;
	setAttr ".cel[53].ep" 0.43156760931015015;
	setAttr ".cel[53].ec" -type "float3" 0.82427931 0.82427931 0.82427931 ;
	setAttr ".cel[54].ep" 0.4338887631893158;
	setAttr ".cel[54].ec" -type "float3" 0.52753878 0.52753878 0.52753878 ;
	setAttr ".cel[55].ep" 0.43955510854721069;
	setAttr ".cel[55].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[56].ep" 0.46693146228790283;
	setAttr ".cel[56].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[57].ep" 0.47109535336494446;
	setAttr ".cel[57].ec" -type "float3" 0.58204401 0.58204401 0.58204401 ;
	setAttr ".cel[58].ep" 0.47266358137130737;
	setAttr ".cel[58].ec" -type "float3" 0.77605873 0.77605873 0.77605873 ;
	setAttr ".cel[59].ep" 0.47450220584869385;
	setAttr ".cel[59].ec" -type "float3" 0.49667758 0.49667758 0.49667758 ;
	setAttr ".cel[60].ep" 0.47899055480957031;
	setAttr ".cel[60].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[61].ep" 0.52228623628616333;
	setAttr ".cel[61].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[62].ep" 0.52644717693328857;
	setAttr ".cel[62].ec" -type "float3" 0.69136161 0.69136161 0.69136161 ;
	setAttr ".cel[63].ep" 0.52801424264907837;
	setAttr ".cel[63].ec" -type "float3" 0.92181551 0.92181551 0.92181551 ;
	setAttr ".cel[64].ep" 0.52985155582427979;
	setAttr ".cel[64].ec" -type "float3" 0.58996195 0.58996195 0.58996195 ;
	setAttr ".cel[65].ep" 0.5343366265296936;
	setAttr ".cel[65].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[66].ep" 0.55596417188644409;
	setAttr ".cel[66].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[67].ep" 0.56116998195648193;
	setAttr ".cel[67].ec" -type "float3" 0.71249294 0.71249294 0.71249294 ;
	setAttr ".cel[68].ep" 0.56313061714172363;
	setAttr ".cel[68].ec" -type "float3" 0.94999057 0.94999057 0.94999057 ;
	setAttr ".cel[69].ep" 0.56542927026748657;
	setAttr ".cel[69].ec" -type "float3" 0.60799396 0.60799396 0.60799396 ;
	setAttr ".cel[70].ep" 0.57104068994522095;
	setAttr ".cel[70].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[71].ep" 0.59030354022979736;
	setAttr ".cel[71].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[72].ep" 0.59621477127075195;
	setAttr ".cel[72].ec" -type "float3" 0.67976034 0.67976034 0.67976034 ;
	setAttr ".cel[73].ep" 0.59844106435775757;
	setAttr ".cel[73].ec" -type "float3" 0.9063471 0.9063471 0.9063471 ;
	setAttr ".cel[74].ep" 0.60105127096176147;
	setAttr ".cel[74].ec" -type "float3" 0.58006215 0.58006215 0.58006215 ;
	setAttr ".cel[75].ep" 0.60742312669754028;
	setAttr ".cel[75].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[76].ep" 0.64493393898010254;
	setAttr ".cel[76].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[77].ep" 0.64976507425308228;
	setAttr ".cel[77].ec" -type "float3" 0.56213236 0.56213236 0.56213236 ;
	setAttr ".cel[78].ep" 0.65158456563949585;
	setAttr ".cel[78].ec" -type "float3" 0.74950981 0.74950981 0.74950981 ;
	setAttr ".cel[79].ep" 0.6537177562713623;
	setAttr ".cel[79].ec" -type "float3" 0.47968626 0.47968626 0.47968626 ;
	setAttr ".cel[80].ep" 0.65892529487609863;
	setAttr ".cel[80].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[81].ep" 0.67698907852172852;
	setAttr ".cel[81].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[82].ep" 0.68319392204284668;
	setAttr ".cel[82].ec" -type "float3" 0.516442 0.516442 0.516442 ;
	setAttr ".cel[83].ep" 0.68553084135055542;
	setAttr ".cel[83].ec" -type "float3" 0.68858939 0.68858939 0.68858939 ;
	setAttr ".cel[84].ep" 0.68827062845230103;
	setAttr ".cel[84].ec" -type "float3" 0.44069719 0.44069719 0.44069719 ;
	setAttr ".cel[85].ep" 0.69495892524719238;
	setAttr ".cel[85].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[86].ep" 0.72360038757324219;
	setAttr ".cel[86].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[87].ep" 0.72904080152511597;
	setAttr ".cel[87].ec" -type "float3" 0.65789533 0.65789533 0.65789533 ;
	setAttr ".cel[88].ep" 0.73108977079391479;
	setAttr ".cel[88].ec" -type "float3" 0.87719375 0.87719375 0.87719375 ;
	setAttr ".cel[89].ep" 0.73349201679229736;
	setAttr ".cel[89].ec" -type "float3" 0.56140399 0.56140399 0.56140399 ;
	setAttr ".cel[90].ep" 0.73935633897781372;
	setAttr ".cel[90].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[91].ep" 0.75927680730819702;
	setAttr ".cel[91].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[92].ep" 0.76436424255371094;
	setAttr ".cel[92].ec" -type "float3" 0.66597819 0.66597819 0.66597819 ;
	setAttr ".cel[93].ep" 0.76628029346466064;
	setAttr ".cel[93].ec" -type "float3" 0.88797086 0.88797086 0.88797086 ;
	setAttr ".cel[94].ep" 0.76852673292160034;
	setAttr ".cel[94].ec" -type "float3" 0.56830138 0.56830138 0.56830138 ;
	setAttr ".cel[95].ep" 0.77401059865951538;
	setAttr ".cel[95].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[96].ep" 0.80285763740539551;
	setAttr ".cel[96].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[97].ep" 0.80830913782119751;
	setAttr ".cel[97].ec" -type "float3" 0.55339295 0.55339295 0.55339295 ;
	setAttr ".cel[98].ep" 0.81036233901977539;
	setAttr ".cel[98].ec" -type "float3" 0.73785728 0.73785728 0.73785728 ;
	setAttr ".cel[99].ep" 0.81276947259902954;
	setAttr ".cel[99].ec" -type "float3" 0.47222865 0.47222865 0.47222865 ;
	setAttr ".cel[100].ep" 0.81864577531814575;
	setAttr ".cel[100].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[101].ep" 0.85066378116607666;
	setAttr ".cel[101].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[102].ep" 0.85574889183044434;
	setAttr ".cel[102].ec" -type "float3" 0.53588539 0.53588539 0.53588539 ;
	setAttr ".cel[103].ep" 0.85766404867172241;
	setAttr ".cel[103].ec" -type "float3" 0.7145139 0.7145139 0.7145139 ;
	setAttr ".cel[104].ep" 0.85990941524505615;
	setAttr ".cel[104].ec" -type "float3" 0.45728889 0.45728889 0.45728889 ;
	setAttr ".cel[105].ep" 0.86539071798324585;
	setAttr ".cel[105].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[106].ep" 0.8941386342048645;
	setAttr ".cel[106].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[107].ep" 0.90052860975265503;
	setAttr ".cel[107].ec" -type "float3" 0.51598108 0.51598108 0.51598108 ;
	setAttr ".cel[108].ep" 0.9029352068901062;
	setAttr ".cel[108].ec" -type "float3" 0.68797475 0.68797475 0.68797475 ;
	setAttr ".cel[109].ep" 0.90575677156448364;
	setAttr ".cel[109].ec" -type "float3" 0.44030386 0.44030386 0.44030386 ;
	setAttr ".cel[110].ep" 0.91264468431472778;
	setAttr ".cel[110].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[111].ep" 0.92870485782623291;
	setAttr ".cel[111].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[112].ep" 0.93414109945297241;
	setAttr ".cel[112].ec" -type "float3" 0.66676939 0.66676939 0.66676939 ;
	setAttr ".cel[113].ep" 0.93618851900100708;
	setAttr ".cel[113].ec" -type "float3" 0.88902587 0.88902587 0.88902587 ;
	setAttr ".cel[114].ep" 0.93858897686004639;
	setAttr ".cel[114].ec" -type "float3" 0.56897652 0.56897652 0.56897652 ;
	setAttr ".cel[115].ep" 0.94444882869720459;
	setAttr ".cel[115].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[116].ep" 0.97209733724594116;
	setAttr ".cel[116].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[117].ep" 0.97667402029037476;
	setAttr ".cel[117].ec" -type "float3" 0.71752721 0.71752721 0.71752721 ;
	setAttr ".cel[118].ep" 0.9783976674079895;
	setAttr ".cel[118].ec" -type "float3" 0.95670295 0.95670295 0.95670295 ;
	setAttr ".cel[119].ep" 0.98041850328445435;
	setAttr ".cel[119].ec" -type "float3" 0.61228985 0.61228985 0.61228985 ;
	setAttr ".cel[120].ep" 0.98535174131393433;
	setAttr ".cel[120].ec" -type "float3" 0.025 0.025 0.025 ;
	setAttr ".cel[121].ep" 1;
	setAttr ".cel[121].ec" -type "float3" 0.025 0.025 0.025 ;
createNode plusMinusAverage -n "MaterialSycamoreVeilSoftPatchX";
	rename -uid "019B1129-FC4B-16AD-2DB9-E693C5F30755";
	setAttr -s 3 ".i1[2]"  -0.7639541;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilSoftPatchX0";
	rename -uid "E35F3E12-9A45-EE67-2E18-5E9F3B0FC9E7";
	setAttr ".i2" 1.7981853756168691;
createNode multDL -n "MaterialSycamoreVeilSoftPatchX1";
	rename -uid "1DF267AF-5645-6E5E-CB0F-AFA286655C8A";
	setAttr ".i2" -0.15732083528458152;
createNode plusMinusAverage -n "MaterialSycamoreVeilSoftPatchY";
	rename -uid "6F4E2DD4-2E49-E587-424E-B794E651232C";
	setAttr -s 3 ".i1[2]"  -1.17556751;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilSoftPatchY0";
	rename -uid "66D315D1-7E4D-B4FB-DB3E-8691A90621EE";
	setAttr ".i2" 0.11392907548713485;
createNode multDL -n "MaterialSycamoreVeilSoftPatchY1";
	rename -uid "191A7DC2-6D4A-5E10-C640-4EBCD7E036F4";
	setAttr ".i2" 1.3022152916231968;
createNode multDL -n "MaterialSycamoreVeilSoftPatchUU";
	rename -uid "A02A0890-0E41-8319-D649-58882C1EF367";
createNode multDL -n "MaterialSycamoreVeilSoftPatchVV";
	rename -uid "8C819517-3647-D566-24F4-8D9A4A9C6E6F";
createNode plusMinusAverage -n "MaterialSycamoreVeilSoftPatchRadius";
	rename -uid "4371D80B-8A4B-C5FB-0804-7E910BBF3CF1";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilSoftPatchRadius0";
	rename -uid "4D9494A9-8840-AA3C-759D-99A25E3F8442";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilSoftPatchRadius1";
	rename -uid "C8DD32C1-854F-6D4A-4BC9-828EDDED70F8";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSycamoreVeilBoundary";
	rename -uid "FFF1E235-D147-4F38-72FC-B7AF03BC371B";
	setAttr -s 4 ".i1[3]"  -0.20999999;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSycamoreVeilBoundary0";
	rename -uid "7948BC2F-0849-FF99-28D9-E7854C2BADAC";
	setAttr ".i2" 0.49;
createNode multDL -n "MaterialSycamoreVeilBoundary1";
	rename -uid "8FC487DC-1249-ABC5-1B5B-9B9EA6F10E31";
	setAttr ".i2" 0.34;
createNode multDL -n "MaterialSycamoreVeilBoundary2";
	rename -uid "D5C8D5D4-5649-7B99-D1E0-21A413A313A5";
	setAttr ".i2" 0.079;
createNode clamp -n "MaterialSycamoreVeilDisintegratedLimit";
	rename -uid "20AE1C2F-2445-7345-DAB4-47A9A3DBF1BB";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilDisintegrated";
	rename -uid "5A6A89ED-D742-9C80-3020-0891EB0DC6B0";
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25999999046325684;
	setAttr ".cel[1].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[2].ep" 0.40000000596046448;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.6600000262260437;
	setAttr ".cel[3].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[4].ep" 0.80000001192092896;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[5].ep" 1;
	setAttr ".cel[5].ec" -type "float3" 0 0 0 ;
createNode plusMinusAverage -n "MaterialSycamoreVeilCarpentry";
	rename -uid "3673BCC2-824F-D8FB-5C4F-B1B5929BF021";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSycamoreVeilCarpentry0";
	rename -uid "41573DDC-914C-5FD5-D5EB-D8915C495F65";
	setAttr ".i2" 0.4;
createNode multDL -n "MaterialSycamoreVeilCarpentry1";
	rename -uid "BD92E7EE-FE46-549E-D14F-AE8B80A9345B";
	setAttr ".i2" 0.19;
createNode multDL -n "MaterialSycamoreVeilCarpentry2";
	rename -uid "0D755EAE-974B-93FD-FD02-26812EC2E92C";
	setAttr ".i2" 0.24;
createNode multDL -n "MaterialSycamoreVeilCarpentry3";
	rename -uid "51F8F875-6440-6907-FFDC-84BB26D0001D";
	setAttr ".i2" 0.17;
createNode noise -n "MaterialSycamoreVeilTide";
	rename -uid "B300C437-F64B-96E3-8C0F-D8912031EB49";
	setAttr ".ra" 0.46000000834465027;
	setAttr ".dm" 4;
	setAttr ".fq" 1;
	setAttr ".nty" 0;
createNode place2dTexture -n "MaterialSycamoreVeilTideMatrix";
	rename -uid "F0E019F4-DC4B-87D0-28FE-69A998B0053F";
	setAttr ".re" -type "float2" 4 3 ;
	setAttr ".of" -type "float2" 0.42193604 0.0054321289 ;
createNode plusMinusAverage -n "MaterialSycamoreVeilIsolines";
	rename -uid "3327C391-8748-B332-5FBA-E2B5096087EF";
	setAttr -s 4 ".i1[3]"  -0.15000001;
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSycamoreVeilIsolines0";
	rename -uid "7A2021EA-694E-36AB-0A4E-CD872575BDE2";
	setAttr ".i2" 0.39;
createNode multDL -n "MaterialSycamoreVeilIsolines1";
	rename -uid "FDDA6572-1F47-FD94-4E71-4B9CA8E3DA42";
	setAttr ".i2" 0.8;
createNode multDL -n "MaterialSycamoreVeilIsolines2";
	rename -uid "4E768220-3540-52F6-3E10-F9BEEAFF9194";
	setAttr ".i2" 0.11;
createNode clamp -n "MaterialSycamoreVeilBloomALimit";
	rename -uid "AE3FC279-8D4F-3F32-FBE9-8C8629936D31";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilBloomA";
	rename -uid "81E91506-4F4F-8D23-C281-2089D2FCA308";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.33300000429153442;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.38699999451637268;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSycamoreVeilBloomBLimit";
	rename -uid "6A9C313B-AF45-2875-83E3-72B1AC1FF08D";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilBloomB";
	rename -uid "15B31E1D-B340-791C-4F2A-9DB2B848AB22";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.51055997610092163;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.52999997138977051;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.54944002628326416;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode clamp -n "MaterialSycamoreVeilBloomCLimit";
	rename -uid "A1BB860A-8441-22F3-2185-2F94D5D4860E";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilBloomC";
	rename -uid "0A770A65-664D-0358-DCF4-16A133699DF1";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.63299000263214111;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.64999997615814209;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.66701000928878784;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[4].ep" 1;
	setAttr ".cel[4].ec" -type "float3" 0 0 0 ;
createNode max -n "MaterialSycamoreVeilBoundaries";
	rename -uid "6B789A9A-774D-6B0C-8E01-2BA6E77F470C";
	setAttr -s 3 ".i";
	setAttr -s 3 ".i";
createNode clamp -n "MaterialSycamoreVeilPallorLimit";
	rename -uid "D9CE266F-1048-781F-D3CD-CD81119849C4";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilPallor";
	rename -uid "E438CF0B-9D4E-0B77-EB3D-BAA70EB209D1";
	setAttr ".in" 2;
	setAttr -s 8 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[1].ep" 0.34000000357627869;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.38400000333786011;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.5130000114440918;
	setAttr ".cel[3].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[4].ep" 0.56000000238418579;
	setAttr ".cel[4].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[5].ep" 0.64999997615814209;
	setAttr ".cel[5].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[6].ep" 0.68999999761581421;
	setAttr ".cel[6].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[7].ep" 1;
	setAttr ".cel[7].ec" -type "float3" 0.86000001 0.86000001 0.86000001 ;
createNode plusMinusAverage -n "MaterialSycamoreVeilMark";
	rename -uid "88A32A99-7446-8C28-0E15-F5A5C3FCB22C";
	setAttr -s 5 ".i1[4]"  0.121;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSycamoreVeilMark0";
	rename -uid "F9D84ECD-4341-DFC1-320B-33A793950BD7";
	setAttr ".i2" 0.69;
createNode multDL -n "MaterialSycamoreVeilMark1";
	rename -uid "99396F11-3349-90A8-76E1-B3AC8F7C3A57";
	setAttr ".i2" 0.12;
createNode multDL -n "MaterialSycamoreVeilMark2";
	rename -uid "00432281-264B-828C-C75F-31868CD7DF0C";
	setAttr ".i2" 0.17;
createNode multDL -n "MaterialSycamoreVeilMark3";
	rename -uid "687B0653-1445-7C5C-B1BD-46962134010A";
	setAttr ".i2" -0.64;
createNode plusMinusAverage -n "MaterialSycamoreVeilProud";
	rename -uid "83F193F7-ED43-128A-A5CA-639FB1BBFF27";
	setAttr -s 5 ".i1[4]"  0.11;
	setAttr -s 4 ".i1";
createNode multDL -n "MaterialSycamoreVeilProud0";
	rename -uid "8A686F85-914C-42D0-7158-94956003206F";
	setAttr ".i2" 0.68;
createNode multDL -n "MaterialSycamoreVeilProud1";
	rename -uid "C4EBADCE-EE46-72B8-81FA-D3AE91F9A7B7";
	setAttr ".i2" 0.11;
createNode multDL -n "MaterialSycamoreVeilProud2";
	rename -uid "54834689-5740-FBF9-A03D-EB96A48FED7B";
	setAttr ".i2" 0.14;
createNode multDL -n "MaterialSycamoreVeilProud3";
	rename -uid "886F8E68-F441-8C47-5141-CEB32891ABCF";
	setAttr ".i2" -0.03;
createNode plusMinusAverage -n "MaterialSycamoreVeilZoneSheen";
	rename -uid "963B75EB-0E41-71BE-96C4-6A89D6DDC9D9";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "MaterialSycamoreVeilZoneSheen0";
	rename -uid "BE6C0F07-0D45-5F4E-AE2A-248313ABE3D5";
	setAttr ".i2" 0.48;
createNode multDL -n "MaterialSycamoreVeilZoneSheen1";
	rename -uid "C9D5E0FC-9A4B-D300-0820-A9977B247994";
	setAttr ".i2" 0.26;
createNode multDL -n "MaterialSycamoreVeilZoneSheen2";
	rename -uid "F2E3A893-0E4C-71C7-616E-6A893A3F2A59";
	setAttr ".i2" 0.26;
createNode plusMinusAverage -n "MaterialSycamoreVeilOldBoard";
	rename -uid "5682FE36-DC42-F277-AF1C-E5BAA27C57D2";
	setAttr -s 2 ".i1[1]"  0.23;
createNode multDL -n "MaterialSycamoreVeilOldBoard0";
	rename -uid "5D78B941-C14B-6F9C-AA9E-7BACEA04C8DC";
	setAttr ".i2" 0.77;
createNode plusMinusAverage -n "MaterialSycamoreVeilFibres";
	rename -uid "D898F545-9448-EDC0-9AC0-AAB8730B55D4";
	setAttr -s 3 ".i1[2]"  0.44;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilFibres0";
	rename -uid "45FD71DC-6F47-383D-8A31-0597B4445775";
	setAttr ".i2" 0.36;
createNode multDL -n "MaterialSycamoreVeilFibres1";
	rename -uid "13FA3D70-3A43-8D55-E498-D9A9B43178D4";
	setAttr ".i2" 0.13;
createNode plusMinusAverage -n "MaterialSycamoreVeilStainDifference";
	rename -uid "2E18ABA4-804F-5E8B-80CC-398A054B8E92";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilStainDifference0";
	rename -uid "6C0D029D-1542-2B00-EA6E-759C739981BD";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilStainDifference1";
	rename -uid "107F695C-C147-4B83-B8B5-A3A325C2F43F";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSycamoreVeilStainAmount";
	rename -uid "7A569CD7-2F4F-0F2D-0E84-8E8D3ED8D536";
createNode plusMinusAverage -n "MaterialSycamoreVeilStain";
	rename -uid "5D047C55-9A48-C507-C111-CB8129A59DE0";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilStain0";
	rename -uid "C330216F-6149-0F99-BF84-5F8B715BFD5E";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilStain1";
	rename -uid "5EAD4F03-154B-7688-0BBF-A0832E746937";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSycamoreVeilFibrousDamageDifference";
	rename -uid "9E62C7F3-9C45-928D-F58F-C2AD523471B9";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilFibrousDamageDifference0";
	rename -uid "2523208E-1B49-8018-A391-5D973CBC8428";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilFibrousDamageDifference1";
	rename -uid "E1BB797E-D740-C980-A002-43BEE9D205D5";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSycamoreVeilFibrousDamageAmount";
	rename -uid "4369D06B-FE42-CFDC-B3CA-83ADB62E0BF3";
createNode plusMinusAverage -n "MaterialSycamoreVeilFibrousDamage";
	rename -uid "1F9E13D3-074B-4D43-2317-98AF39AA2469";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilFibrousDamage0";
	rename -uid "326B6B55-D843-2AD9-5FD7-E9975FAE186B";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilFibrousDamage1";
	rename -uid "5C4B4EE4-9B48-AB92-E582-B29D469EFAA9";
	setAttr ".i2" 1;
createNode plusMinusAverage -n "MaterialSycamoreVeilLossOfFinishDifference";
	rename -uid "E47E983F-5245-334B-ED89-388344BD2464";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilLossOfFinishDifference0";
	rename -uid "E8F75BF9-0B4A-9535-C5BF-53BB17F25E95";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilLossOfFinishDifference1";
	rename -uid "CB7BA10D-4147-9AC7-682B-9D8F5D94F3C6";
	setAttr ".i2" -1;
createNode multDL -n "MaterialSycamoreVeilLossOfFinishAmount";
	rename -uid "CF942C6A-6B4F-986E-EBB3-4598DB9B6ADB";
createNode plusMinusAverage -n "MaterialSycamoreVeilLossOfFinish";
	rename -uid "DCE4EE9A-2942-81CC-AAB9-0CB868D51468";
	setAttr -s 3 ".i1[2]"  0;
	setAttr -s 2 ".i1";
createNode multDL -n "MaterialSycamoreVeilLossOfFinish0";
	rename -uid "C4BDD9AE-8847-8911-3FAB-CCA6B08E0C90";
	setAttr ".i2" 1;
createNode multDL -n "MaterialSycamoreVeilLossOfFinish1";
	rename -uid "260B2E96-C040-115E-2CA0-C99210170A06";
	setAttr ".i2" 1;
createNode clamp -n "MaterialSycamoreVeilColourInputLimit";
	rename -uid "691D6E93-B34A-6C7F-BED9-84AE15DD749F";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSycamoreVeilReliefInputLimit";
	rename -uid "6EB83BB2-AB4D-BD18-F6ED-5EAF909047AA";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode clamp -n "MaterialSycamoreVeilFinishInputLimit";
	rename -uid "7BB02285-1F45-CE1B-CCED-B1A11D3C09F3";
	setAttr ".mx" -type "float3" 0.99998999 0 0 ;
createNode ramp -n "MaterialSycamoreVeilBody";
	rename -uid "D32CBA6E-954D-0901-92D5-859005517218";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.14000000059604645;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.011612245 0.0069954102 ;
	setAttr ".cel[1].ep" 0.33500000834465027;
	setAttr ".cel[1].ec" -type "float3" 0.23839757 0.11193243 0.038204372 ;
	setAttr ".cel[2].ep" 0.56999999284744263;
	setAttr ".cel[2].ec" -type "float3" 0.47353148 0.31398872 0.14995979 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.69387174 0.59720176 0.3277781 ;
createNode ramp -n "MaterialSycamoreVeilFinish";
	rename -uid "4045FCF6-064B-A76E-ADB9-0CBA93A14F12";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.094999998807907104;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.69499999 0.69499999 0.69499999 ;
	setAttr ".cel[2].ep" 0.75999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.5 0.5 0.5 ;
createNode ramp -n "MaterialSycamoreVeilFieldSection";
	rename -uid "1827A53F-8C47-5E9C-7709-50B93925C702";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.017999999 0.017999999 0.017999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.447 0.447 0.447 ;
	setAttr ".cel[2].ep" 0.89999997615814209;
	setAttr ".cel[2].ec" -type "float3" 0.94 0.94 0.94 ;
createNode aiStandardSurface -n "MaterialSycamoreVeil";
	rename -uid "252DD113-6E40-A5A3-F3D2-25B3485003CE";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 9.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 15.5 -min 0 -at "double";
	addAttr -ci true -k true -sn "depthCm" -ln "depthCm" -dv 0.041999999999999996 -min 
		0 -at "double";
	addAttr -ci true -k true -sn "largeMm" -ln "largeMm" -dv 47.8 -min 0 -at "double";
	addAttr -ci true -k true -sn "midMm" -ln "midMm" -dv 3.42 -min 0 -at "double";
	addAttr -ci true -k true -sn "fineMm" -ln "fineMm" -dv 0.198 -min 0 -at "double";
	addAttr -ci true -sn "compositionChart" -ln "compositionChart" -dt "string";
	setAttr ".specular_IOR" 1.4780000448226929;
	setAttr ".specular_anisotropy" 0.31799998879432678;
	setAttr ".subsurface" 0.18999999761581421;
	setAttr ".subsurface_scale" 0.074;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".compositionChart" -type "string" (
		"{\"book\": \"TimberLoss\", \"cm\": [9.8, 15.5, 0.041999999999999996], \"componentUuid\": \"2957cb6c-47fc-56c5-8b34-1fdc421e9e8d\", \"composition\": \"Maple-family hardwood with fungal discolouration\", \"depthCm\": 0.041999999999999996, \"digest\": \"62cee656f64df714942e23967edaff83b8064320d88459b01a8272cfdc24179c\", \"domain\": \"surfaceHeight\", \"evidence\": \"Pale and buff areas interrupted by narrow broken lines. Wood-grain, colour and relief choices on a local damaged patch. Microscopic composition and strength are unresolved. No procedural gain or loss of liquid or wood mass.\", \"family\": \"Spalting\", \"fineMm\": 0.198, \"finish\": \"Softened by rough parallel tool strokes\", \"heightCm\": 15.5, \"high\": 0.89, \"ior\": 1.478, \"key\": \"SycamoreVeil\", \"largeMm\": 47.8, \"layerUuid\": \"fe826ef3-5aba-58ae-b088-742b071778f7\", \"liquid\": false, \"low\": 0.5, \"midMm\": 3.42, \"name\": \"Sycamore billet, dark lines\", \"objectUuid\": \"571c191c-17c2-5c81-99c4-ef9505f9cba1\", \"offset\": 0.5, \"opacity\": 1.0, \"orientation\": \"+V along the fibres. +U across the growth. +N out of the original face.\", \"placement\": \"Outer end of an unworked billet in a joiner\\u2019s rack\", \"placementRules\": {\"opposite\": null, \"phase\": \"stored\", \"pores\": \"unresolved\", \"position\": [0.5, 0.859, 0.554, 0.765], \"profile\": {\"angle\": -5, \"count\": 12, \"cut\": 0.027, \"warp\": 0.159}, \"seat\": \"6ea85f05-be43-576e-80a1-41523741c2ea\", \"side\": 1, \"support\": {\"asset\": \"Sycamore\", \"book\": \"Joiner\", \"digest\": \"55433ff6b31d6791d239470c6a65f6e1ccb0f50a609dfe5785ec5d53bd6e58dd\", \"kind\": \"support\", \"uuid\": \"f360ecf5-e4ba-5331-b5d0-c8734930ace7\"}}, \"process\": \"study_fungus_zone\", \"runs\": 12, \"settings\": {\"anisotropy\": 0.318, \"coat\": 0.01, \"subsurface\": 0.19, \"subsurfaceMm\": 0.74}, \"sources\": [\"https://www.wood-database.com/spalted-maple/\", \"https://www.spab.org.uk/advice/timber-decaying-fungi\"], \"structure\": \"Spreading fine contour and isolated stain\", \"tones\": [\"231c14\", \"865e37\", \"b7986c\", \"d9cb9b\"], \"units\": \"Physical spans, grains and relief in mm. Local charts in cm. Side in the fixed rest frame.\", \"uuid\": \"9ab4cb99-2dbd-599a-b5d9-10c190faf2bf\", \"warpFraction\": 0.159, \"widthCm\": 9.8}");
createNode bump2d -n "MaterialSycamoreVeilImpression";
	rename -uid "3CF50A06-0742-5230-782A-D5890451CB90";
	setAttr ".bd" 0.041999999433755875;
createNode shadingEngine -n "MaterialSycamoreVeilCasting";
	rename -uid "42FACDCF-4248-76E7-99D2-768AEB16D09E";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "F069272D-3744-77C3-5085-8ABA38A614D8";
createNode polyCube -n "polyCube9";
	rename -uid "DAE133EC-3A4A-E8E7-60CE-7EADC0121CA7";
	setAttr ".w" 9.8;
	setAttr ".h" 2.156;
	setAttr ".d" 15.5;
	setAttr ".cuv" 4;
createNode polyBevel3 -n "polyBevel9";
	rename -uid "14F6B82D-D046-9A54-026F-158AEF94A70E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "e[0:11]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".f" 0.063;
	setAttr ".sg" 3;
createNode multiplyDivide -n "MaterialSycamoreVeilRead";
	rename -uid "13ECA5CB-D943-C3E4-C431-EE8703CBE9C4";
	setAttr ".i1" -type "float3" 0.47546914 0.77887559 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "95855995-4947-5D1F-C8A9-1D954AE1EA1E";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "D99F5297-294D-9A7C-09FE-D2A191C3A465";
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
	setAttr -s 11 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 15 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 797 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 149 ".tx";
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
connectAttr "polyBevel1.out" "MaterialSillCubesCouponShape.i";
connectAttr "polyBevel2.out" "MaterialLedgerFaultCouponShape.i";
connectAttr "polyBevel3.out" "MaterialCellarRiserCouponShape.i";
connectAttr "polyBevel4.out" "MaterialCaskFootCouponShape.i";
connectAttr "polyBevel5.out" "MaterialBleachedJoistCouponShape.i";
connectAttr "polyBevel6.out" "MaterialPaleBeechCouponShape.i";
connectAttr "polyBevel7.out" "MaterialBastRagCouponShape.i";
connectAttr "polyBevel8.out" "MaterialMapleLineCouponShape.i";
connectAttr "polyBevel9.out" "MaterialSycamoreVeilCouponShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSillCubesCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialLedgerFaultCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCellarRiserCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialCaskFootCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBleachedJoistCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialPaleBeechCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialBastRagCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialMapleLineCasting.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "MaterialSycamoreVeilCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSillCubesCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialLedgerFaultCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCellarRiserCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialCaskFootCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBleachedJoistCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialPaleBeechCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialBastRagCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialMapleLineCasting.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "MaterialSycamoreVeilCasting.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "MaterialSillCubesBreadthFrame.o" "MaterialSillCubesBreadth.uv";
connectAttr "MaterialSillCubesBreadthFrame.ofs" "MaterialSillCubesBreadth.fs";
connectAttr "MaterialSillCubesLengthFrame.o" "MaterialSillCubesLength.uv";
connectAttr "MaterialSillCubesLengthFrame.ofs" "MaterialSillCubesLength.fs";
connectAttr "MaterialSillCubesColourCloudMatrix.o" "MaterialSillCubesColourCloud.uv"
		;
connectAttr "MaterialSillCubesColourCloudMatrix.ofs" "MaterialSillCubesColourCloud.fs"
		;
connectAttr "MaterialSillCubesVelourMatrix.o" "MaterialSillCubesVelour.uv";
connectAttr "MaterialSillCubesVelourMatrix.ofs" "MaterialSillCubesVelour.fs";
connectAttr "MaterialSillCubesFinalToothMatrix.o" "MaterialSillCubesFinalTooth.uv"
		;
connectAttr "MaterialSillCubesFinalToothMatrix.ofs" "MaterialSillCubesFinalTooth.fs"
		;
connectAttr "MaterialSillCubesWoodRunsMatrix.o" "MaterialSillCubesWoodRuns.uv";
connectAttr "MaterialSillCubesWoodRunsMatrix.ofs" "MaterialSillCubesWoodRuns.fs"
		;
connectAttr "MaterialSillCubesSkipsMatrix.o" "MaterialSillCubesSkips.uv";
connectAttr "MaterialSillCubesSkipsMatrix.ofs" "MaterialSillCubesSkips.fs";
connectAttr "MaterialSillCubesKnotRotationMatrix.o" "MaterialSillCubesKnotRotation.uv"
		;
connectAttr "MaterialSillCubesKnotRotationMatrix.ofs" "MaterialSillCubesKnotRotation.fs"
		;
connectAttr "MaterialSillCubesVerticalWander0.o" "MaterialSillCubesVerticalWander.i1[0]"
		;
connectAttr "MaterialSillCubesVerticalWander1.o" "MaterialSillCubesVerticalWander.i1[1]"
		;
connectAttr "MaterialSillCubesVerticalWander2.o" "MaterialSillCubesVerticalWander.i1[2]"
		;
connectAttr "MaterialSillCubesBreadth.ocr" "MaterialSillCubesVerticalWander0.i1"
		;
connectAttr "MaterialSillCubesKnotRotation.ocr" "MaterialSillCubesVerticalWander1.i1"
		;
connectAttr "MaterialSillCubesSkips.ocr" "MaterialSillCubesVerticalWander2.i1";
connectAttr "MaterialSillCubesCrossBreak0.o" "MaterialSillCubesCrossBreak.i1[0]"
		;
connectAttr "MaterialSillCubesCrossBreak1.o" "MaterialSillCubesCrossBreak.i1[1]"
		;
connectAttr "MaterialSillCubesCrossBreak2.o" "MaterialSillCubesCrossBreak.i1[2]"
		;
connectAttr "MaterialSillCubesLength.ocr" "MaterialSillCubesCrossBreak0.i1";
connectAttr "MaterialSillCubesColourCloud.ocr" "MaterialSillCubesCrossBreak1.i1"
		;
connectAttr "MaterialSillCubesWoodRuns.ocr" "MaterialSillCubesCrossBreak2.i1";
connectAttr "MaterialSillCubesVerticalWander.o1" "MaterialSillCubesEarlywoodLimit.ipr"
		;
connectAttr "MaterialSillCubesEarlywoodLimit.opr" "MaterialSillCubesEarlywood.v"
		;
connectAttr "MaterialSillCubesSoftPatchX0.o" "MaterialSillCubesSoftPatchX.i1[0]"
		;
connectAttr "MaterialSillCubesSoftPatchX1.o" "MaterialSillCubesSoftPatchX.i1[1]"
		;
connectAttr "MaterialSillCubesBreadth.ocr" "MaterialSillCubesSoftPatchX0.i1";
connectAttr "MaterialSillCubesLength.ocr" "MaterialSillCubesSoftPatchX1.i1";
connectAttr "MaterialSillCubesSoftPatchY0.o" "MaterialSillCubesSoftPatchY.i1[0]"
		;
connectAttr "MaterialSillCubesSoftPatchY1.o" "MaterialSillCubesSoftPatchY.i1[1]"
		;
connectAttr "MaterialSillCubesBreadth.ocr" "MaterialSillCubesSoftPatchY0.i1";
connectAttr "MaterialSillCubesLength.ocr" "MaterialSillCubesSoftPatchY1.i1";
connectAttr "MaterialSillCubesSoftPatchX.o1" "MaterialSillCubesSoftPatchUU.i1";
connectAttr "MaterialSillCubesSoftPatchX.o1" "MaterialSillCubesSoftPatchUU.i2";
connectAttr "MaterialSillCubesSoftPatchY.o1" "MaterialSillCubesSoftPatchVV.i1";
connectAttr "MaterialSillCubesSoftPatchY.o1" "MaterialSillCubesSoftPatchVV.i2";
connectAttr "MaterialSillCubesSoftPatchRadius0.o" "MaterialSillCubesSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialSillCubesSoftPatchRadius1.o" "MaterialSillCubesSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialSillCubesSoftPatchUU.o" "MaterialSillCubesSoftPatchRadius0.i1"
		;
connectAttr "MaterialSillCubesSoftPatchVV.o" "MaterialSillCubesSoftPatchRadius1.i1"
		;
connectAttr "MaterialSillCubesBoundary0.o" "MaterialSillCubesBoundary.i1[0]";
connectAttr "MaterialSillCubesBoundary1.o" "MaterialSillCubesBoundary.i1[1]";
connectAttr "MaterialSillCubesBoundary2.o" "MaterialSillCubesBoundary.i1[2]";
connectAttr "MaterialSillCubesSoftPatchRadius.o1" "MaterialSillCubesBoundary0.i1"
		;
connectAttr "MaterialSillCubesColourCloud.ocr" "MaterialSillCubesBoundary1.i1";
connectAttr "MaterialSillCubesVelour.ocr" "MaterialSillCubesBoundary2.i1";
connectAttr "MaterialSillCubesBoundary.o1" "MaterialSillCubesDisintegratedLimit.ipr"
		;
connectAttr "MaterialSillCubesDisintegratedLimit.opr" "MaterialSillCubesDisintegrated.v"
		;
connectAttr "MaterialSillCubesCarpentry0.o" "MaterialSillCubesCarpentry.i1[0]";
connectAttr "MaterialSillCubesCarpentry1.o" "MaterialSillCubesCarpentry.i1[1]";
connectAttr "MaterialSillCubesCarpentry2.o" "MaterialSillCubesCarpentry.i1[2]";
connectAttr "MaterialSillCubesCarpentry3.o" "MaterialSillCubesCarpentry.i1[3]";
connectAttr "MaterialSillCubesWoodRuns.ocr" "MaterialSillCubesCarpentry0.i1";
connectAttr "MaterialSillCubesEarlywood.ocr" "MaterialSillCubesCarpentry1.i1";
connectAttr "MaterialSillCubesSkips.ocr" "MaterialSillCubesCarpentry2.i1";
connectAttr "MaterialSillCubesColourCloud.ocr" "MaterialSillCubesCarpentry3.i1";
connectAttr "MaterialSillCubesVerticalWander.o1" "MaterialSillCubesLongFractureLimit.ipr"
		;
connectAttr "MaterialSillCubesLongFractureLimit.opr" "MaterialSillCubesLongFracture.v"
		;
connectAttr "MaterialSillCubesCrossBreak.o1" "MaterialSillCubesShortFractureLimit.ipr"
		;
connectAttr "MaterialSillCubesShortFractureLimit.opr" "MaterialSillCubesShortFracture.v"
		;
connectAttr "MaterialSillCubesColourCloud.ocr" "MaterialSillCubesArrestedLimit.ipr"
		;
connectAttr "MaterialSillCubesArrestedLimit.opr" "MaterialSillCubesArrested.v";
connectAttr "MaterialSillCubesShortFracture.ocr" "MaterialSillCubesBrittle.i1";
connectAttr "MaterialSillCubesArrested.ocr" "MaterialSillCubesBrittle.i2";
connectAttr "MaterialSillCubesLongFracture.ocr" "MaterialSillCubesBrittleLines.i[0]"
		;
connectAttr "MaterialSillCubesBrittle.o" "MaterialSillCubesBrittleLines.i[1]";
connectAttr "MaterialSillCubesBrittleLines.o" "MaterialSillCubesLipsLimit.ipr";
connectAttr "MaterialSillCubesLipsLimit.opr" "MaterialSillCubesLips.v";
connectAttr "MaterialSillCubesCore0.o" "MaterialSillCubesCore.i1[0]";
connectAttr "MaterialSillCubesCore1.o" "MaterialSillCubesCore.i1[1]";
connectAttr "MaterialSillCubesCore2.o" "MaterialSillCubesCore.i1[2]";
connectAttr "MaterialSillCubesCore3.o" "MaterialSillCubesCore.i1[3]";
connectAttr "MaterialSillCubesCarpentry.o1" "MaterialSillCubesCore0.i1";
connectAttr "MaterialSillCubesBrittleLines.o" "MaterialSillCubesCore1.i1";
connectAttr "MaterialSillCubesLips.ocr" "MaterialSillCubesCore2.i1";
connectAttr "MaterialSillCubesFinalTooth.ocr" "MaterialSillCubesCore3.i1";
connectAttr "MaterialSillCubesUnseated0.o" "MaterialSillCubesUnseated.i1[0]";
connectAttr "MaterialSillCubesUnseated1.o" "MaterialSillCubesUnseated.i1[1]";
connectAttr "MaterialSillCubesUnseated2.o" "MaterialSillCubesUnseated.i1[2]";
connectAttr "MaterialSillCubesUnseated3.o" "MaterialSillCubesUnseated.i1[3]";
connectAttr "MaterialSillCubesLips.ocr" "MaterialSillCubesUnseated0.i1";
connectAttr "MaterialSillCubesBrittleLines.o" "MaterialSillCubesUnseated1.i1";
connectAttr "MaterialSillCubesWoodRuns.ocr" "MaterialSillCubesUnseated2.i1";
connectAttr "MaterialSillCubesFinalTooth.ocr" "MaterialSillCubesUnseated3.i1";
connectAttr "MaterialSillCubesPoles0.o" "MaterialSillCubesPoles.i1[0]";
connectAttr "MaterialSillCubesPoles1.o" "MaterialSillCubesPoles.i1[1]";
connectAttr "MaterialSillCubesPoles2.o" "MaterialSillCubesPoles.i1[2]";
connectAttr "MaterialSillCubesLips.ocr" "MaterialSillCubesPoles0.i1";
connectAttr "MaterialSillCubesFinalTooth.ocr" "MaterialSillCubesPoles1.i1";
connectAttr "MaterialSillCubesKnotRotation.ocr" "MaterialSillCubesPoles2.i1";
connectAttr "MaterialSillCubesOldBoard0.o" "MaterialSillCubesOldBoard.i1[0]";
connectAttr "MaterialSillCubesCarpentry.o1" "MaterialSillCubesOldBoard0.i1";
connectAttr "MaterialSillCubesFibres0.o" "MaterialSillCubesFibres.i1[0]";
connectAttr "MaterialSillCubesFibres1.o" "MaterialSillCubesFibres.i1[1]";
connectAttr "MaterialSillCubesCarpentry.o1" "MaterialSillCubesFibres0.i1";
connectAttr "MaterialSillCubesFinalTooth.ocr" "MaterialSillCubesFibres1.i1";
connectAttr "MaterialSillCubesStainDifference0.o" "MaterialSillCubesStainDifference.i1[0]"
		;
connectAttr "MaterialSillCubesStainDifference1.o" "MaterialSillCubesStainDifference.i1[1]"
		;
connectAttr "MaterialSillCubesCore.o1" "MaterialSillCubesStainDifference0.i1";
connectAttr "MaterialSillCubesOldBoard.o1" "MaterialSillCubesStainDifference1.i1"
		;
connectAttr "MaterialSillCubesStainDifference.o1" "MaterialSillCubesStainAmount.i1"
		;
connectAttr "MaterialSillCubesDisintegrated.ocr" "MaterialSillCubesStainAmount.i2"
		;
connectAttr "MaterialSillCubesStain0.o" "MaterialSillCubesStain.i1[0]";
connectAttr "MaterialSillCubesStain1.o" "MaterialSillCubesStain.i1[1]";
connectAttr "MaterialSillCubesOldBoard.o1" "MaterialSillCubesStain0.i1";
connectAttr "MaterialSillCubesStainAmount.o" "MaterialSillCubesStain1.i1";
connectAttr "MaterialSillCubesFibrousDamageDifference0.o" "MaterialSillCubesFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialSillCubesFibrousDamageDifference1.o" "MaterialSillCubesFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialSillCubesUnseated.o1" "MaterialSillCubesFibrousDamageDifference0.i1"
		;
connectAttr "MaterialSillCubesFibres.o1" "MaterialSillCubesFibrousDamageDifference1.i1"
		;
connectAttr "MaterialSillCubesFibrousDamageDifference.o1" "MaterialSillCubesFibrousDamageAmount.i1"
		;
connectAttr "MaterialSillCubesDisintegrated.ocr" "MaterialSillCubesFibrousDamageAmount.i2"
		;
connectAttr "MaterialSillCubesFibrousDamage0.o" "MaterialSillCubesFibrousDamage.i1[0]"
		;
connectAttr "MaterialSillCubesFibrousDamage1.o" "MaterialSillCubesFibrousDamage.i1[1]"
		;
connectAttr "MaterialSillCubesFibres.o1" "MaterialSillCubesFibrousDamage0.i1";
connectAttr "MaterialSillCubesFibrousDamageAmount.o" "MaterialSillCubesFibrousDamage1.i1"
		;
connectAttr "MaterialSillCubesLossOfFinishDifference0.o" "MaterialSillCubesLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialSillCubesLossOfFinishDifference1.o" "MaterialSillCubesLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialSillCubesPoles.o1" "MaterialSillCubesLossOfFinishDifference0.i1"
		;
connectAttr "MaterialSillCubesCarpentry.o1" "MaterialSillCubesLossOfFinishDifference1.i1"
		;
connectAttr "MaterialSillCubesLossOfFinishDifference.o1" "MaterialSillCubesLossOfFinishAmount.i1"
		;
connectAttr "MaterialSillCubesDisintegrated.ocr" "MaterialSillCubesLossOfFinishAmount.i2"
		;
connectAttr "MaterialSillCubesLossOfFinish0.o" "MaterialSillCubesLossOfFinish.i1[0]"
		;
connectAttr "MaterialSillCubesLossOfFinish1.o" "MaterialSillCubesLossOfFinish.i1[1]"
		;
connectAttr "MaterialSillCubesCarpentry.o1" "MaterialSillCubesLossOfFinish0.i1";
connectAttr "MaterialSillCubesLossOfFinishAmount.o" "MaterialSillCubesLossOfFinish1.i1"
		;
connectAttr "MaterialSillCubesStain.o1" "MaterialSillCubesColourInputLimit.ipr";
connectAttr "MaterialSillCubesFibrousDamage.o1" "MaterialSillCubesReliefInputLimit.ipr"
		;
connectAttr "MaterialSillCubesLossOfFinish.o1" "MaterialSillCubesFinishInputLimit.ipr"
		;
connectAttr "MaterialSillCubesColourInputLimit.opr" "MaterialSillCubesBody.v";
connectAttr "MaterialSillCubesFinishInputLimit.opr" "MaterialSillCubesFinish.v";
connectAttr "MaterialSillCubesReliefInputLimit.opr" "MaterialSillCubesFieldSection.v"
		;
connectAttr "MaterialSillCubesBody.oc" "MaterialSillCubes.base_color";
connectAttr "MaterialSillCubesFinish.ocr" "MaterialSillCubes.specular_roughness"
		;
connectAttr "MaterialSillCubesImpression.o" "MaterialSillCubes.n";
connectAttr "MaterialSillCubesBody.oc" "MaterialSillCubes.subsurface_color";
connectAttr "MaterialSillCubesFieldSection.ocr" "MaterialSillCubesImpression.bv"
		;
connectAttr "MaterialSillCubes.out" "MaterialSillCubesCasting.ss";
connectAttr "MaterialSillCubesCouponShape.iog" "MaterialSillCubesCasting.dsm" -na
		;
connectAttr "MaterialSillCubesCasting.msg" "materialInfo1.sg";
connectAttr "polyCube1.out" "polyBevel1.ip";
connectAttr "MaterialSillCubesCouponShape.wm" "polyBevel1.mp";
connectAttr "MaterialSillCubesFieldSection.ocr" "MaterialSillCubesRead.i1x";
connectAttr "MaterialSillCubesFinish.ocr" "MaterialSillCubesRead.i1y";
connectAttr "MaterialLedgerFaultBreadthFrame.o" "MaterialLedgerFaultBreadth.uv";
connectAttr "MaterialLedgerFaultBreadthFrame.ofs" "MaterialLedgerFaultBreadth.fs"
		;
connectAttr "MaterialLedgerFaultLengthFrame.o" "MaterialLedgerFaultLength.uv";
connectAttr "MaterialLedgerFaultLengthFrame.ofs" "MaterialLedgerFaultLength.fs";
connectAttr "MaterialLedgerFaultColourCloudMatrix.o" "MaterialLedgerFaultColourCloud.uv"
		;
connectAttr "MaterialLedgerFaultColourCloudMatrix.ofs" "MaterialLedgerFaultColourCloud.fs"
		;
connectAttr "MaterialLedgerFaultVelourMatrix.o" "MaterialLedgerFaultVelour.uv";
connectAttr "MaterialLedgerFaultVelourMatrix.ofs" "MaterialLedgerFaultVelour.fs"
		;
connectAttr "MaterialLedgerFaultFinalToothMatrix.o" "MaterialLedgerFaultFinalTooth.uv"
		;
connectAttr "MaterialLedgerFaultFinalToothMatrix.ofs" "MaterialLedgerFaultFinalTooth.fs"
		;
connectAttr "MaterialLedgerFaultWoodRunsMatrix.o" "MaterialLedgerFaultWoodRuns.uv"
		;
connectAttr "MaterialLedgerFaultWoodRunsMatrix.ofs" "MaterialLedgerFaultWoodRuns.fs"
		;
connectAttr "MaterialLedgerFaultSkipsMatrix.o" "MaterialLedgerFaultSkips.uv";
connectAttr "MaterialLedgerFaultSkipsMatrix.ofs" "MaterialLedgerFaultSkips.fs";
connectAttr "MaterialLedgerFaultKnotRotationMatrix.o" "MaterialLedgerFaultKnotRotation.uv"
		;
connectAttr "MaterialLedgerFaultKnotRotationMatrix.ofs" "MaterialLedgerFaultKnotRotation.fs"
		;
connectAttr "MaterialLedgerFaultVerticalWander0.o" "MaterialLedgerFaultVerticalWander.i1[0]"
		;
connectAttr "MaterialLedgerFaultVerticalWander1.o" "MaterialLedgerFaultVerticalWander.i1[1]"
		;
connectAttr "MaterialLedgerFaultVerticalWander2.o" "MaterialLedgerFaultVerticalWander.i1[2]"
		;
connectAttr "MaterialLedgerFaultBreadth.ocr" "MaterialLedgerFaultVerticalWander0.i1"
		;
connectAttr "MaterialLedgerFaultKnotRotation.ocr" "MaterialLedgerFaultVerticalWander1.i1"
		;
connectAttr "MaterialLedgerFaultSkips.ocr" "MaterialLedgerFaultVerticalWander2.i1"
		;
connectAttr "MaterialLedgerFaultCrossBreak0.o" "MaterialLedgerFaultCrossBreak.i1[0]"
		;
connectAttr "MaterialLedgerFaultCrossBreak1.o" "MaterialLedgerFaultCrossBreak.i1[1]"
		;
connectAttr "MaterialLedgerFaultCrossBreak2.o" "MaterialLedgerFaultCrossBreak.i1[2]"
		;
connectAttr "MaterialLedgerFaultLength.ocr" "MaterialLedgerFaultCrossBreak0.i1";
connectAttr "MaterialLedgerFaultColourCloud.ocr" "MaterialLedgerFaultCrossBreak1.i1"
		;
connectAttr "MaterialLedgerFaultWoodRuns.ocr" "MaterialLedgerFaultCrossBreak2.i1"
		;
connectAttr "MaterialLedgerFaultVerticalWander.o1" "MaterialLedgerFaultEarlywoodLimit.ipr"
		;
connectAttr "MaterialLedgerFaultEarlywoodLimit.opr" "MaterialLedgerFaultEarlywood.v"
		;
connectAttr "MaterialLedgerFaultSoftPatchX0.o" "MaterialLedgerFaultSoftPatchX.i1[0]"
		;
connectAttr "MaterialLedgerFaultSoftPatchX1.o" "MaterialLedgerFaultSoftPatchX.i1[1]"
		;
connectAttr "MaterialLedgerFaultBreadth.ocr" "MaterialLedgerFaultSoftPatchX0.i1"
		;
connectAttr "MaterialLedgerFaultLength.ocr" "MaterialLedgerFaultSoftPatchX1.i1";
connectAttr "MaterialLedgerFaultSoftPatchY0.o" "MaterialLedgerFaultSoftPatchY.i1[0]"
		;
connectAttr "MaterialLedgerFaultSoftPatchY1.o" "MaterialLedgerFaultSoftPatchY.i1[1]"
		;
connectAttr "MaterialLedgerFaultBreadth.ocr" "MaterialLedgerFaultSoftPatchY0.i1"
		;
connectAttr "MaterialLedgerFaultLength.ocr" "MaterialLedgerFaultSoftPatchY1.i1";
connectAttr "MaterialLedgerFaultSoftPatchX.o1" "MaterialLedgerFaultSoftPatchUU.i1"
		;
connectAttr "MaterialLedgerFaultSoftPatchX.o1" "MaterialLedgerFaultSoftPatchUU.i2"
		;
connectAttr "MaterialLedgerFaultSoftPatchY.o1" "MaterialLedgerFaultSoftPatchVV.i1"
		;
connectAttr "MaterialLedgerFaultSoftPatchY.o1" "MaterialLedgerFaultSoftPatchVV.i2"
		;
connectAttr "MaterialLedgerFaultSoftPatchRadius0.o" "MaterialLedgerFaultSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialLedgerFaultSoftPatchRadius1.o" "MaterialLedgerFaultSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialLedgerFaultSoftPatchUU.o" "MaterialLedgerFaultSoftPatchRadius0.i1"
		;
connectAttr "MaterialLedgerFaultSoftPatchVV.o" "MaterialLedgerFaultSoftPatchRadius1.i1"
		;
connectAttr "MaterialLedgerFaultBoundary0.o" "MaterialLedgerFaultBoundary.i1[0]"
		;
connectAttr "MaterialLedgerFaultBoundary1.o" "MaterialLedgerFaultBoundary.i1[1]"
		;
connectAttr "MaterialLedgerFaultBoundary2.o" "MaterialLedgerFaultBoundary.i1[2]"
		;
connectAttr "MaterialLedgerFaultSoftPatchRadius.o1" "MaterialLedgerFaultBoundary0.i1"
		;
connectAttr "MaterialLedgerFaultColourCloud.ocr" "MaterialLedgerFaultBoundary1.i1"
		;
connectAttr "MaterialLedgerFaultVelour.ocr" "MaterialLedgerFaultBoundary2.i1";
connectAttr "MaterialLedgerFaultBoundary.o1" "MaterialLedgerFaultDisintegratedLimit.ipr"
		;
connectAttr "MaterialLedgerFaultDisintegratedLimit.opr" "MaterialLedgerFaultDisintegrated.v"
		;
connectAttr "MaterialLedgerFaultCarpentry0.o" "MaterialLedgerFaultCarpentry.i1[0]"
		;
connectAttr "MaterialLedgerFaultCarpentry1.o" "MaterialLedgerFaultCarpentry.i1[1]"
		;
connectAttr "MaterialLedgerFaultCarpentry2.o" "MaterialLedgerFaultCarpentry.i1[2]"
		;
connectAttr "MaterialLedgerFaultCarpentry3.o" "MaterialLedgerFaultCarpentry.i1[3]"
		;
connectAttr "MaterialLedgerFaultWoodRuns.ocr" "MaterialLedgerFaultCarpentry0.i1"
		;
connectAttr "MaterialLedgerFaultEarlywood.ocr" "MaterialLedgerFaultCarpentry1.i1"
		;
connectAttr "MaterialLedgerFaultSkips.ocr" "MaterialLedgerFaultCarpentry2.i1";
connectAttr "MaterialLedgerFaultColourCloud.ocr" "MaterialLedgerFaultCarpentry3.i1"
		;
connectAttr "MaterialLedgerFaultVerticalWander.o1" "MaterialLedgerFaultLongFractureLimit.ipr"
		;
connectAttr "MaterialLedgerFaultLongFractureLimit.opr" "MaterialLedgerFaultLongFracture.v"
		;
connectAttr "MaterialLedgerFaultCrossBreak.o1" "MaterialLedgerFaultShortFractureLimit.ipr"
		;
connectAttr "MaterialLedgerFaultShortFractureLimit.opr" "MaterialLedgerFaultShortFracture.v"
		;
connectAttr "MaterialLedgerFaultColourCloud.ocr" "MaterialLedgerFaultArrestedLimit.ipr"
		;
connectAttr "MaterialLedgerFaultArrestedLimit.opr" "MaterialLedgerFaultArrested.v"
		;
connectAttr "MaterialLedgerFaultShortFracture.ocr" "MaterialLedgerFaultBrittle.i1"
		;
connectAttr "MaterialLedgerFaultArrested.ocr" "MaterialLedgerFaultBrittle.i2";
connectAttr "MaterialLedgerFaultLongFracture.ocr" "MaterialLedgerFaultBrittleLines.i[0]"
		;
connectAttr "MaterialLedgerFaultBrittle.o" "MaterialLedgerFaultBrittleLines.i[1]"
		;
connectAttr "MaterialLedgerFaultBrittleLines.o" "MaterialLedgerFaultLipsLimit.ipr"
		;
connectAttr "MaterialLedgerFaultLipsLimit.opr" "MaterialLedgerFaultLips.v";
connectAttr "MaterialLedgerFaultCore0.o" "MaterialLedgerFaultCore.i1[0]";
connectAttr "MaterialLedgerFaultCore1.o" "MaterialLedgerFaultCore.i1[1]";
connectAttr "MaterialLedgerFaultCore2.o" "MaterialLedgerFaultCore.i1[2]";
connectAttr "MaterialLedgerFaultCore3.o" "MaterialLedgerFaultCore.i1[3]";
connectAttr "MaterialLedgerFaultCarpentry.o1" "MaterialLedgerFaultCore0.i1";
connectAttr "MaterialLedgerFaultBrittleLines.o" "MaterialLedgerFaultCore1.i1";
connectAttr "MaterialLedgerFaultLips.ocr" "MaterialLedgerFaultCore2.i1";
connectAttr "MaterialLedgerFaultFinalTooth.ocr" "MaterialLedgerFaultCore3.i1";
connectAttr "MaterialLedgerFaultUnseated0.o" "MaterialLedgerFaultUnseated.i1[0]"
		;
connectAttr "MaterialLedgerFaultUnseated1.o" "MaterialLedgerFaultUnseated.i1[1]"
		;
connectAttr "MaterialLedgerFaultUnseated2.o" "MaterialLedgerFaultUnseated.i1[2]"
		;
connectAttr "MaterialLedgerFaultUnseated3.o" "MaterialLedgerFaultUnseated.i1[3]"
		;
connectAttr "MaterialLedgerFaultLips.ocr" "MaterialLedgerFaultUnseated0.i1";
connectAttr "MaterialLedgerFaultBrittleLines.o" "MaterialLedgerFaultUnseated1.i1"
		;
connectAttr "MaterialLedgerFaultWoodRuns.ocr" "MaterialLedgerFaultUnseated2.i1";
connectAttr "MaterialLedgerFaultFinalTooth.ocr" "MaterialLedgerFaultUnseated3.i1"
		;
connectAttr "MaterialLedgerFaultPoles0.o" "MaterialLedgerFaultPoles.i1[0]";
connectAttr "MaterialLedgerFaultPoles1.o" "MaterialLedgerFaultPoles.i1[1]";
connectAttr "MaterialLedgerFaultPoles2.o" "MaterialLedgerFaultPoles.i1[2]";
connectAttr "MaterialLedgerFaultLips.ocr" "MaterialLedgerFaultPoles0.i1";
connectAttr "MaterialLedgerFaultFinalTooth.ocr" "MaterialLedgerFaultPoles1.i1";
connectAttr "MaterialLedgerFaultKnotRotation.ocr" "MaterialLedgerFaultPoles2.i1"
		;
connectAttr "MaterialLedgerFaultOldBoard0.o" "MaterialLedgerFaultOldBoard.i1[0]"
		;
connectAttr "MaterialLedgerFaultCarpentry.o1" "MaterialLedgerFaultOldBoard0.i1";
connectAttr "MaterialLedgerFaultFibres0.o" "MaterialLedgerFaultFibres.i1[0]";
connectAttr "MaterialLedgerFaultFibres1.o" "MaterialLedgerFaultFibres.i1[1]";
connectAttr "MaterialLedgerFaultCarpentry.o1" "MaterialLedgerFaultFibres0.i1";
connectAttr "MaterialLedgerFaultFinalTooth.ocr" "MaterialLedgerFaultFibres1.i1";
connectAttr "MaterialLedgerFaultStainDifference0.o" "MaterialLedgerFaultStainDifference.i1[0]"
		;
connectAttr "MaterialLedgerFaultStainDifference1.o" "MaterialLedgerFaultStainDifference.i1[1]"
		;
connectAttr "MaterialLedgerFaultCore.o1" "MaterialLedgerFaultStainDifference0.i1"
		;
connectAttr "MaterialLedgerFaultOldBoard.o1" "MaterialLedgerFaultStainDifference1.i1"
		;
connectAttr "MaterialLedgerFaultStainDifference.o1" "MaterialLedgerFaultStainAmount.i1"
		;
connectAttr "MaterialLedgerFaultDisintegrated.ocr" "MaterialLedgerFaultStainAmount.i2"
		;
connectAttr "MaterialLedgerFaultStain0.o" "MaterialLedgerFaultStain.i1[0]";
connectAttr "MaterialLedgerFaultStain1.o" "MaterialLedgerFaultStain.i1[1]";
connectAttr "MaterialLedgerFaultOldBoard.o1" "MaterialLedgerFaultStain0.i1";
connectAttr "MaterialLedgerFaultStainAmount.o" "MaterialLedgerFaultStain1.i1";
connectAttr "MaterialLedgerFaultFibrousDamageDifference0.o" "MaterialLedgerFaultFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialLedgerFaultFibrousDamageDifference1.o" "MaterialLedgerFaultFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialLedgerFaultUnseated.o1" "MaterialLedgerFaultFibrousDamageDifference0.i1"
		;
connectAttr "MaterialLedgerFaultFibres.o1" "MaterialLedgerFaultFibrousDamageDifference1.i1"
		;
connectAttr "MaterialLedgerFaultFibrousDamageDifference.o1" "MaterialLedgerFaultFibrousDamageAmount.i1"
		;
connectAttr "MaterialLedgerFaultDisintegrated.ocr" "MaterialLedgerFaultFibrousDamageAmount.i2"
		;
connectAttr "MaterialLedgerFaultFibrousDamage0.o" "MaterialLedgerFaultFibrousDamage.i1[0]"
		;
connectAttr "MaterialLedgerFaultFibrousDamage1.o" "MaterialLedgerFaultFibrousDamage.i1[1]"
		;
connectAttr "MaterialLedgerFaultFibres.o1" "MaterialLedgerFaultFibrousDamage0.i1"
		;
connectAttr "MaterialLedgerFaultFibrousDamageAmount.o" "MaterialLedgerFaultFibrousDamage1.i1"
		;
connectAttr "MaterialLedgerFaultLossOfFinishDifference0.o" "MaterialLedgerFaultLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialLedgerFaultLossOfFinishDifference1.o" "MaterialLedgerFaultLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialLedgerFaultPoles.o1" "MaterialLedgerFaultLossOfFinishDifference0.i1"
		;
connectAttr "MaterialLedgerFaultCarpentry.o1" "MaterialLedgerFaultLossOfFinishDifference1.i1"
		;
connectAttr "MaterialLedgerFaultLossOfFinishDifference.o1" "MaterialLedgerFaultLossOfFinishAmount.i1"
		;
connectAttr "MaterialLedgerFaultDisintegrated.ocr" "MaterialLedgerFaultLossOfFinishAmount.i2"
		;
connectAttr "MaterialLedgerFaultLossOfFinish0.o" "MaterialLedgerFaultLossOfFinish.i1[0]"
		;
connectAttr "MaterialLedgerFaultLossOfFinish1.o" "MaterialLedgerFaultLossOfFinish.i1[1]"
		;
connectAttr "MaterialLedgerFaultCarpentry.o1" "MaterialLedgerFaultLossOfFinish0.i1"
		;
connectAttr "MaterialLedgerFaultLossOfFinishAmount.o" "MaterialLedgerFaultLossOfFinish1.i1"
		;
connectAttr "MaterialLedgerFaultStain.o1" "MaterialLedgerFaultColourInputLimit.ipr"
		;
connectAttr "MaterialLedgerFaultFibrousDamage.o1" "MaterialLedgerFaultReliefInputLimit.ipr"
		;
connectAttr "MaterialLedgerFaultLossOfFinish.o1" "MaterialLedgerFaultFinishInputLimit.ipr"
		;
connectAttr "MaterialLedgerFaultColourInputLimit.opr" "MaterialLedgerFaultBody.v"
		;
connectAttr "MaterialLedgerFaultFinishInputLimit.opr" "MaterialLedgerFaultFinish.v"
		;
connectAttr "MaterialLedgerFaultReliefInputLimit.opr" "MaterialLedgerFaultFieldSection.v"
		;
connectAttr "MaterialLedgerFaultBody.oc" "MaterialLedgerFault.base_color";
connectAttr "MaterialLedgerFaultFinish.ocr" "MaterialLedgerFault.specular_roughness"
		;
connectAttr "MaterialLedgerFaultImpression.o" "MaterialLedgerFault.n";
connectAttr "MaterialLedgerFaultBody.oc" "MaterialLedgerFault.subsurface_color";
connectAttr "MaterialLedgerFaultFieldSection.ocr" "MaterialLedgerFaultImpression.bv"
		;
connectAttr "MaterialLedgerFault.out" "MaterialLedgerFaultCasting.ss";
connectAttr "MaterialLedgerFaultCouponShape.iog" "MaterialLedgerFaultCasting.dsm"
		 -na;
connectAttr "MaterialLedgerFaultCasting.msg" "materialInfo2.sg";
connectAttr "polyCube2.out" "polyBevel2.ip";
connectAttr "MaterialLedgerFaultCouponShape.wm" "polyBevel2.mp";
connectAttr "MaterialLedgerFaultFieldSection.ocr" "MaterialLedgerFaultRead.i1x";
connectAttr "MaterialLedgerFaultFinish.ocr" "MaterialLedgerFaultRead.i1y";
connectAttr "MaterialCellarRiserBreadthFrame.o" "MaterialCellarRiserBreadth.uv";
connectAttr "MaterialCellarRiserBreadthFrame.ofs" "MaterialCellarRiserBreadth.fs"
		;
connectAttr "MaterialCellarRiserLengthFrame.o" "MaterialCellarRiserLength.uv";
connectAttr "MaterialCellarRiserLengthFrame.ofs" "MaterialCellarRiserLength.fs";
connectAttr "MaterialCellarRiserColourCloudMatrix.o" "MaterialCellarRiserColourCloud.uv"
		;
connectAttr "MaterialCellarRiserColourCloudMatrix.ofs" "MaterialCellarRiserColourCloud.fs"
		;
connectAttr "MaterialCellarRiserVelourMatrix.o" "MaterialCellarRiserVelour.uv";
connectAttr "MaterialCellarRiserVelourMatrix.ofs" "MaterialCellarRiserVelour.fs"
		;
connectAttr "MaterialCellarRiserFinalToothMatrix.o" "MaterialCellarRiserFinalTooth.uv"
		;
connectAttr "MaterialCellarRiserFinalToothMatrix.ofs" "MaterialCellarRiserFinalTooth.fs"
		;
connectAttr "MaterialCellarRiserWoodRunsMatrix.o" "MaterialCellarRiserWoodRuns.uv"
		;
connectAttr "MaterialCellarRiserWoodRunsMatrix.ofs" "MaterialCellarRiserWoodRuns.fs"
		;
connectAttr "MaterialCellarRiserSkipsMatrix.o" "MaterialCellarRiserSkips.uv";
connectAttr "MaterialCellarRiserSkipsMatrix.ofs" "MaterialCellarRiserSkips.fs";
connectAttr "MaterialCellarRiserKnotRotationMatrix.o" "MaterialCellarRiserKnotRotation.uv"
		;
connectAttr "MaterialCellarRiserKnotRotationMatrix.ofs" "MaterialCellarRiserKnotRotation.fs"
		;
connectAttr "MaterialCellarRiserVerticalWander0.o" "MaterialCellarRiserVerticalWander.i1[0]"
		;
connectAttr "MaterialCellarRiserVerticalWander1.o" "MaterialCellarRiserVerticalWander.i1[1]"
		;
connectAttr "MaterialCellarRiserVerticalWander2.o" "MaterialCellarRiserVerticalWander.i1[2]"
		;
connectAttr "MaterialCellarRiserBreadth.ocr" "MaterialCellarRiserVerticalWander0.i1"
		;
connectAttr "MaterialCellarRiserKnotRotation.ocr" "MaterialCellarRiserVerticalWander1.i1"
		;
connectAttr "MaterialCellarRiserSkips.ocr" "MaterialCellarRiserVerticalWander2.i1"
		;
connectAttr "MaterialCellarRiserCrossBreak0.o" "MaterialCellarRiserCrossBreak.i1[0]"
		;
connectAttr "MaterialCellarRiserCrossBreak1.o" "MaterialCellarRiserCrossBreak.i1[1]"
		;
connectAttr "MaterialCellarRiserCrossBreak2.o" "MaterialCellarRiserCrossBreak.i1[2]"
		;
connectAttr "MaterialCellarRiserLength.ocr" "MaterialCellarRiserCrossBreak0.i1";
connectAttr "MaterialCellarRiserColourCloud.ocr" "MaterialCellarRiserCrossBreak1.i1"
		;
connectAttr "MaterialCellarRiserWoodRuns.ocr" "MaterialCellarRiserCrossBreak2.i1"
		;
connectAttr "MaterialCellarRiserVerticalWander.o1" "MaterialCellarRiserEarlywoodLimit.ipr"
		;
connectAttr "MaterialCellarRiserEarlywoodLimit.opr" "MaterialCellarRiserEarlywood.v"
		;
connectAttr "MaterialCellarRiserSoftPatchX0.o" "MaterialCellarRiserSoftPatchX.i1[0]"
		;
connectAttr "MaterialCellarRiserSoftPatchX1.o" "MaterialCellarRiserSoftPatchX.i1[1]"
		;
connectAttr "MaterialCellarRiserBreadth.ocr" "MaterialCellarRiserSoftPatchX0.i1"
		;
connectAttr "MaterialCellarRiserLength.ocr" "MaterialCellarRiserSoftPatchX1.i1";
connectAttr "MaterialCellarRiserSoftPatchY0.o" "MaterialCellarRiserSoftPatchY.i1[0]"
		;
connectAttr "MaterialCellarRiserSoftPatchY1.o" "MaterialCellarRiserSoftPatchY.i1[1]"
		;
connectAttr "MaterialCellarRiserBreadth.ocr" "MaterialCellarRiserSoftPatchY0.i1"
		;
connectAttr "MaterialCellarRiserLength.ocr" "MaterialCellarRiserSoftPatchY1.i1";
connectAttr "MaterialCellarRiserSoftPatchX.o1" "MaterialCellarRiserSoftPatchUU.i1"
		;
connectAttr "MaterialCellarRiserSoftPatchX.o1" "MaterialCellarRiserSoftPatchUU.i2"
		;
connectAttr "MaterialCellarRiserSoftPatchY.o1" "MaterialCellarRiserSoftPatchVV.i1"
		;
connectAttr "MaterialCellarRiserSoftPatchY.o1" "MaterialCellarRiserSoftPatchVV.i2"
		;
connectAttr "MaterialCellarRiserSoftPatchRadius0.o" "MaterialCellarRiserSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialCellarRiserSoftPatchRadius1.o" "MaterialCellarRiserSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialCellarRiserSoftPatchUU.o" "MaterialCellarRiserSoftPatchRadius0.i1"
		;
connectAttr "MaterialCellarRiserSoftPatchVV.o" "MaterialCellarRiserSoftPatchRadius1.i1"
		;
connectAttr "MaterialCellarRiserBoundary0.o" "MaterialCellarRiserBoundary.i1[0]"
		;
connectAttr "MaterialCellarRiserBoundary1.o" "MaterialCellarRiserBoundary.i1[1]"
		;
connectAttr "MaterialCellarRiserBoundary2.o" "MaterialCellarRiserBoundary.i1[2]"
		;
connectAttr "MaterialCellarRiserSoftPatchRadius.o1" "MaterialCellarRiserBoundary0.i1"
		;
connectAttr "MaterialCellarRiserColourCloud.ocr" "MaterialCellarRiserBoundary1.i1"
		;
connectAttr "MaterialCellarRiserVelour.ocr" "MaterialCellarRiserBoundary2.i1";
connectAttr "MaterialCellarRiserBoundary.o1" "MaterialCellarRiserDisintegratedLimit.ipr"
		;
connectAttr "MaterialCellarRiserDisintegratedLimit.opr" "MaterialCellarRiserDisintegrated.v"
		;
connectAttr "MaterialCellarRiserCarpentry0.o" "MaterialCellarRiserCarpentry.i1[0]"
		;
connectAttr "MaterialCellarRiserCarpentry1.o" "MaterialCellarRiserCarpentry.i1[1]"
		;
connectAttr "MaterialCellarRiserCarpentry2.o" "MaterialCellarRiserCarpentry.i1[2]"
		;
connectAttr "MaterialCellarRiserCarpentry3.o" "MaterialCellarRiserCarpentry.i1[3]"
		;
connectAttr "MaterialCellarRiserWoodRuns.ocr" "MaterialCellarRiserCarpentry0.i1"
		;
connectAttr "MaterialCellarRiserEarlywood.ocr" "MaterialCellarRiserCarpentry1.i1"
		;
connectAttr "MaterialCellarRiserSkips.ocr" "MaterialCellarRiserCarpentry2.i1";
connectAttr "MaterialCellarRiserColourCloud.ocr" "MaterialCellarRiserCarpentry3.i1"
		;
connectAttr "MaterialCellarRiserVerticalWander.o1" "MaterialCellarRiserLongFractureLimit.ipr"
		;
connectAttr "MaterialCellarRiserLongFractureLimit.opr" "MaterialCellarRiserLongFracture.v"
		;
connectAttr "MaterialCellarRiserCrossBreak.o1" "MaterialCellarRiserShortFractureLimit.ipr"
		;
connectAttr "MaterialCellarRiserShortFractureLimit.opr" "MaterialCellarRiserShortFracture.v"
		;
connectAttr "MaterialCellarRiserColourCloud.ocr" "MaterialCellarRiserArrestedLimit.ipr"
		;
connectAttr "MaterialCellarRiserArrestedLimit.opr" "MaterialCellarRiserArrested.v"
		;
connectAttr "MaterialCellarRiserShortFracture.ocr" "MaterialCellarRiserBrittle.i1"
		;
connectAttr "MaterialCellarRiserArrested.ocr" "MaterialCellarRiserBrittle.i2";
connectAttr "MaterialCellarRiserLongFracture.ocr" "MaterialCellarRiserBrittleLines.i[0]"
		;
connectAttr "MaterialCellarRiserBrittle.o" "MaterialCellarRiserBrittleLines.i[1]"
		;
connectAttr "MaterialCellarRiserBrittleLines.o" "MaterialCellarRiserLipsLimit.ipr"
		;
connectAttr "MaterialCellarRiserLipsLimit.opr" "MaterialCellarRiserLips.v";
connectAttr "MaterialCellarRiserCore0.o" "MaterialCellarRiserCore.i1[0]";
connectAttr "MaterialCellarRiserCore1.o" "MaterialCellarRiserCore.i1[1]";
connectAttr "MaterialCellarRiserCore2.o" "MaterialCellarRiserCore.i1[2]";
connectAttr "MaterialCellarRiserCore3.o" "MaterialCellarRiserCore.i1[3]";
connectAttr "MaterialCellarRiserCarpentry.o1" "MaterialCellarRiserCore0.i1";
connectAttr "MaterialCellarRiserBrittleLines.o" "MaterialCellarRiserCore1.i1";
connectAttr "MaterialCellarRiserLips.ocr" "MaterialCellarRiserCore2.i1";
connectAttr "MaterialCellarRiserFinalTooth.ocr" "MaterialCellarRiserCore3.i1";
connectAttr "MaterialCellarRiserUnseated0.o" "MaterialCellarRiserUnseated.i1[0]"
		;
connectAttr "MaterialCellarRiserUnseated1.o" "MaterialCellarRiserUnseated.i1[1]"
		;
connectAttr "MaterialCellarRiserUnseated2.o" "MaterialCellarRiserUnseated.i1[2]"
		;
connectAttr "MaterialCellarRiserUnseated3.o" "MaterialCellarRiserUnseated.i1[3]"
		;
connectAttr "MaterialCellarRiserLips.ocr" "MaterialCellarRiserUnseated0.i1";
connectAttr "MaterialCellarRiserBrittleLines.o" "MaterialCellarRiserUnseated1.i1"
		;
connectAttr "MaterialCellarRiserWoodRuns.ocr" "MaterialCellarRiserUnseated2.i1";
connectAttr "MaterialCellarRiserFinalTooth.ocr" "MaterialCellarRiserUnseated3.i1"
		;
connectAttr "MaterialCellarRiserPoles0.o" "MaterialCellarRiserPoles.i1[0]";
connectAttr "MaterialCellarRiserPoles1.o" "MaterialCellarRiserPoles.i1[1]";
connectAttr "MaterialCellarRiserPoles2.o" "MaterialCellarRiserPoles.i1[2]";
connectAttr "MaterialCellarRiserLips.ocr" "MaterialCellarRiserPoles0.i1";
connectAttr "MaterialCellarRiserFinalTooth.ocr" "MaterialCellarRiserPoles1.i1";
connectAttr "MaterialCellarRiserKnotRotation.ocr" "MaterialCellarRiserPoles2.i1"
		;
connectAttr "MaterialCellarRiserOldBoard0.o" "MaterialCellarRiserOldBoard.i1[0]"
		;
connectAttr "MaterialCellarRiserCarpentry.o1" "MaterialCellarRiserOldBoard0.i1";
connectAttr "MaterialCellarRiserFibres0.o" "MaterialCellarRiserFibres.i1[0]";
connectAttr "MaterialCellarRiserFibres1.o" "MaterialCellarRiserFibres.i1[1]";
connectAttr "MaterialCellarRiserCarpentry.o1" "MaterialCellarRiserFibres0.i1";
connectAttr "MaterialCellarRiserFinalTooth.ocr" "MaterialCellarRiserFibres1.i1";
connectAttr "MaterialCellarRiserStainDifference0.o" "MaterialCellarRiserStainDifference.i1[0]"
		;
connectAttr "MaterialCellarRiserStainDifference1.o" "MaterialCellarRiserStainDifference.i1[1]"
		;
connectAttr "MaterialCellarRiserCore.o1" "MaterialCellarRiserStainDifference0.i1"
		;
connectAttr "MaterialCellarRiserOldBoard.o1" "MaterialCellarRiserStainDifference1.i1"
		;
connectAttr "MaterialCellarRiserStainDifference.o1" "MaterialCellarRiserStainAmount.i1"
		;
connectAttr "MaterialCellarRiserDisintegrated.ocr" "MaterialCellarRiserStainAmount.i2"
		;
connectAttr "MaterialCellarRiserStain0.o" "MaterialCellarRiserStain.i1[0]";
connectAttr "MaterialCellarRiserStain1.o" "MaterialCellarRiserStain.i1[1]";
connectAttr "MaterialCellarRiserOldBoard.o1" "MaterialCellarRiserStain0.i1";
connectAttr "MaterialCellarRiserStainAmount.o" "MaterialCellarRiserStain1.i1";
connectAttr "MaterialCellarRiserFibrousDamageDifference0.o" "MaterialCellarRiserFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialCellarRiserFibrousDamageDifference1.o" "MaterialCellarRiserFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialCellarRiserUnseated.o1" "MaterialCellarRiserFibrousDamageDifference0.i1"
		;
connectAttr "MaterialCellarRiserFibres.o1" "MaterialCellarRiserFibrousDamageDifference1.i1"
		;
connectAttr "MaterialCellarRiserFibrousDamageDifference.o1" "MaterialCellarRiserFibrousDamageAmount.i1"
		;
connectAttr "MaterialCellarRiserDisintegrated.ocr" "MaterialCellarRiserFibrousDamageAmount.i2"
		;
connectAttr "MaterialCellarRiserFibrousDamage0.o" "MaterialCellarRiserFibrousDamage.i1[0]"
		;
connectAttr "MaterialCellarRiserFibrousDamage1.o" "MaterialCellarRiserFibrousDamage.i1[1]"
		;
connectAttr "MaterialCellarRiserFibres.o1" "MaterialCellarRiserFibrousDamage0.i1"
		;
connectAttr "MaterialCellarRiserFibrousDamageAmount.o" "MaterialCellarRiserFibrousDamage1.i1"
		;
connectAttr "MaterialCellarRiserLossOfFinishDifference0.o" "MaterialCellarRiserLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialCellarRiserLossOfFinishDifference1.o" "MaterialCellarRiserLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialCellarRiserPoles.o1" "MaterialCellarRiserLossOfFinishDifference0.i1"
		;
connectAttr "MaterialCellarRiserCarpentry.o1" "MaterialCellarRiserLossOfFinishDifference1.i1"
		;
connectAttr "MaterialCellarRiserLossOfFinishDifference.o1" "MaterialCellarRiserLossOfFinishAmount.i1"
		;
connectAttr "MaterialCellarRiserDisintegrated.ocr" "MaterialCellarRiserLossOfFinishAmount.i2"
		;
connectAttr "MaterialCellarRiserLossOfFinish0.o" "MaterialCellarRiserLossOfFinish.i1[0]"
		;
connectAttr "MaterialCellarRiserLossOfFinish1.o" "MaterialCellarRiserLossOfFinish.i1[1]"
		;
connectAttr "MaterialCellarRiserCarpentry.o1" "MaterialCellarRiserLossOfFinish0.i1"
		;
connectAttr "MaterialCellarRiserLossOfFinishAmount.o" "MaterialCellarRiserLossOfFinish1.i1"
		;
connectAttr "MaterialCellarRiserStain.o1" "MaterialCellarRiserColourInputLimit.ipr"
		;
connectAttr "MaterialCellarRiserFibrousDamage.o1" "MaterialCellarRiserReliefInputLimit.ipr"
		;
connectAttr "MaterialCellarRiserLossOfFinish.o1" "MaterialCellarRiserFinishInputLimit.ipr"
		;
connectAttr "MaterialCellarRiserColourInputLimit.opr" "MaterialCellarRiserBody.v"
		;
connectAttr "MaterialCellarRiserFinishInputLimit.opr" "MaterialCellarRiserFinish.v"
		;
connectAttr "MaterialCellarRiserReliefInputLimit.opr" "MaterialCellarRiserFieldSection.v"
		;
connectAttr "MaterialCellarRiserBody.oc" "MaterialCellarRiser.base_color";
connectAttr "MaterialCellarRiserFinish.ocr" "MaterialCellarRiser.specular_roughness"
		;
connectAttr "MaterialCellarRiserImpression.o" "MaterialCellarRiser.n";
connectAttr "MaterialCellarRiserBody.oc" "MaterialCellarRiser.subsurface_color";
connectAttr "MaterialCellarRiserFieldSection.ocr" "MaterialCellarRiserImpression.bv"
		;
connectAttr "MaterialCellarRiser.out" "MaterialCellarRiserCasting.ss";
connectAttr "MaterialCellarRiserCouponShape.iog" "MaterialCellarRiserCasting.dsm"
		 -na;
connectAttr "MaterialCellarRiserCasting.msg" "materialInfo3.sg";
connectAttr "polyCube3.out" "polyBevel3.ip";
connectAttr "MaterialCellarRiserCouponShape.wm" "polyBevel3.mp";
connectAttr "MaterialCellarRiserFieldSection.ocr" "MaterialCellarRiserRead.i1x";
connectAttr "MaterialCellarRiserFinish.ocr" "MaterialCellarRiserRead.i1y";
connectAttr "MaterialCaskFootBreadthFrame.o" "MaterialCaskFootBreadth.uv";
connectAttr "MaterialCaskFootBreadthFrame.ofs" "MaterialCaskFootBreadth.fs";
connectAttr "MaterialCaskFootLengthFrame.o" "MaterialCaskFootLength.uv";
connectAttr "MaterialCaskFootLengthFrame.ofs" "MaterialCaskFootLength.fs";
connectAttr "MaterialCaskFootColourCloudMatrix.o" "MaterialCaskFootColourCloud.uv"
		;
connectAttr "MaterialCaskFootColourCloudMatrix.ofs" "MaterialCaskFootColourCloud.fs"
		;
connectAttr "MaterialCaskFootVelourMatrix.o" "MaterialCaskFootVelour.uv";
connectAttr "MaterialCaskFootVelourMatrix.ofs" "MaterialCaskFootVelour.fs";
connectAttr "MaterialCaskFootFinalToothMatrix.o" "MaterialCaskFootFinalTooth.uv"
		;
connectAttr "MaterialCaskFootFinalToothMatrix.ofs" "MaterialCaskFootFinalTooth.fs"
		;
connectAttr "MaterialCaskFootWoodRunsMatrix.o" "MaterialCaskFootWoodRuns.uv";
connectAttr "MaterialCaskFootWoodRunsMatrix.ofs" "MaterialCaskFootWoodRuns.fs";
connectAttr "MaterialCaskFootSkipsMatrix.o" "MaterialCaskFootSkips.uv";
connectAttr "MaterialCaskFootSkipsMatrix.ofs" "MaterialCaskFootSkips.fs";
connectAttr "MaterialCaskFootKnotRotationMatrix.o" "MaterialCaskFootKnotRotation.uv"
		;
connectAttr "MaterialCaskFootKnotRotationMatrix.ofs" "MaterialCaskFootKnotRotation.fs"
		;
connectAttr "MaterialCaskFootVerticalWander0.o" "MaterialCaskFootVerticalWander.i1[0]"
		;
connectAttr "MaterialCaskFootVerticalWander1.o" "MaterialCaskFootVerticalWander.i1[1]"
		;
connectAttr "MaterialCaskFootVerticalWander2.o" "MaterialCaskFootVerticalWander.i1[2]"
		;
connectAttr "MaterialCaskFootBreadth.ocr" "MaterialCaskFootVerticalWander0.i1";
connectAttr "MaterialCaskFootKnotRotation.ocr" "MaterialCaskFootVerticalWander1.i1"
		;
connectAttr "MaterialCaskFootSkips.ocr" "MaterialCaskFootVerticalWander2.i1";
connectAttr "MaterialCaskFootCrossBreak0.o" "MaterialCaskFootCrossBreak.i1[0]";
connectAttr "MaterialCaskFootCrossBreak1.o" "MaterialCaskFootCrossBreak.i1[1]";
connectAttr "MaterialCaskFootCrossBreak2.o" "MaterialCaskFootCrossBreak.i1[2]";
connectAttr "MaterialCaskFootLength.ocr" "MaterialCaskFootCrossBreak0.i1";
connectAttr "MaterialCaskFootColourCloud.ocr" "MaterialCaskFootCrossBreak1.i1";
connectAttr "MaterialCaskFootWoodRuns.ocr" "MaterialCaskFootCrossBreak2.i1";
connectAttr "MaterialCaskFootVerticalWander.o1" "MaterialCaskFootEarlywoodLimit.ipr"
		;
connectAttr "MaterialCaskFootEarlywoodLimit.opr" "MaterialCaskFootEarlywood.v";
connectAttr "MaterialCaskFootSoftPatchX0.o" "MaterialCaskFootSoftPatchX.i1[0]";
connectAttr "MaterialCaskFootSoftPatchX1.o" "MaterialCaskFootSoftPatchX.i1[1]";
connectAttr "MaterialCaskFootBreadth.ocr" "MaterialCaskFootSoftPatchX0.i1";
connectAttr "MaterialCaskFootLength.ocr" "MaterialCaskFootSoftPatchX1.i1";
connectAttr "MaterialCaskFootSoftPatchY0.o" "MaterialCaskFootSoftPatchY.i1[0]";
connectAttr "MaterialCaskFootSoftPatchY1.o" "MaterialCaskFootSoftPatchY.i1[1]";
connectAttr "MaterialCaskFootBreadth.ocr" "MaterialCaskFootSoftPatchY0.i1";
connectAttr "MaterialCaskFootLength.ocr" "MaterialCaskFootSoftPatchY1.i1";
connectAttr "MaterialCaskFootSoftPatchX.o1" "MaterialCaskFootSoftPatchUU.i1";
connectAttr "MaterialCaskFootSoftPatchX.o1" "MaterialCaskFootSoftPatchUU.i2";
connectAttr "MaterialCaskFootSoftPatchY.o1" "MaterialCaskFootSoftPatchVV.i1";
connectAttr "MaterialCaskFootSoftPatchY.o1" "MaterialCaskFootSoftPatchVV.i2";
connectAttr "MaterialCaskFootSoftPatchRadius0.o" "MaterialCaskFootSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialCaskFootSoftPatchRadius1.o" "MaterialCaskFootSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialCaskFootSoftPatchUU.o" "MaterialCaskFootSoftPatchRadius0.i1"
		;
connectAttr "MaterialCaskFootSoftPatchVV.o" "MaterialCaskFootSoftPatchRadius1.i1"
		;
connectAttr "MaterialCaskFootBoundary0.o" "MaterialCaskFootBoundary.i1[0]";
connectAttr "MaterialCaskFootBoundary1.o" "MaterialCaskFootBoundary.i1[1]";
connectAttr "MaterialCaskFootBoundary2.o" "MaterialCaskFootBoundary.i1[2]";
connectAttr "MaterialCaskFootSoftPatchRadius.o1" "MaterialCaskFootBoundary0.i1";
connectAttr "MaterialCaskFootColourCloud.ocr" "MaterialCaskFootBoundary1.i1";
connectAttr "MaterialCaskFootVelour.ocr" "MaterialCaskFootBoundary2.i1";
connectAttr "MaterialCaskFootBoundary.o1" "MaterialCaskFootDisintegratedLimit.ipr"
		;
connectAttr "MaterialCaskFootDisintegratedLimit.opr" "MaterialCaskFootDisintegrated.v"
		;
connectAttr "MaterialCaskFootCarpentry0.o" "MaterialCaskFootCarpentry.i1[0]";
connectAttr "MaterialCaskFootCarpentry1.o" "MaterialCaskFootCarpentry.i1[1]";
connectAttr "MaterialCaskFootCarpentry2.o" "MaterialCaskFootCarpentry.i1[2]";
connectAttr "MaterialCaskFootCarpentry3.o" "MaterialCaskFootCarpentry.i1[3]";
connectAttr "MaterialCaskFootWoodRuns.ocr" "MaterialCaskFootCarpentry0.i1";
connectAttr "MaterialCaskFootEarlywood.ocr" "MaterialCaskFootCarpentry1.i1";
connectAttr "MaterialCaskFootSkips.ocr" "MaterialCaskFootCarpentry2.i1";
connectAttr "MaterialCaskFootColourCloud.ocr" "MaterialCaskFootCarpentry3.i1";
connectAttr "MaterialCaskFootVerticalWander.o1" "MaterialCaskFootLongFractureLimit.ipr"
		;
connectAttr "MaterialCaskFootLongFractureLimit.opr" "MaterialCaskFootLongFracture.v"
		;
connectAttr "MaterialCaskFootCrossBreak.o1" "MaterialCaskFootShortFractureLimit.ipr"
		;
connectAttr "MaterialCaskFootShortFractureLimit.opr" "MaterialCaskFootShortFracture.v"
		;
connectAttr "MaterialCaskFootColourCloud.ocr" "MaterialCaskFootArrestedLimit.ipr"
		;
connectAttr "MaterialCaskFootArrestedLimit.opr" "MaterialCaskFootArrested.v";
connectAttr "MaterialCaskFootShortFracture.ocr" "MaterialCaskFootBrittle.i1";
connectAttr "MaterialCaskFootArrested.ocr" "MaterialCaskFootBrittle.i2";
connectAttr "MaterialCaskFootLongFracture.ocr" "MaterialCaskFootBrittleLines.i[0]"
		;
connectAttr "MaterialCaskFootBrittle.o" "MaterialCaskFootBrittleLines.i[1]";
connectAttr "MaterialCaskFootBrittleLines.o" "MaterialCaskFootLipsLimit.ipr";
connectAttr "MaterialCaskFootLipsLimit.opr" "MaterialCaskFootLips.v";
connectAttr "MaterialCaskFootCore0.o" "MaterialCaskFootCore.i1[0]";
connectAttr "MaterialCaskFootCore1.o" "MaterialCaskFootCore.i1[1]";
connectAttr "MaterialCaskFootCore2.o" "MaterialCaskFootCore.i1[2]";
connectAttr "MaterialCaskFootCore3.o" "MaterialCaskFootCore.i1[3]";
connectAttr "MaterialCaskFootCarpentry.o1" "MaterialCaskFootCore0.i1";
connectAttr "MaterialCaskFootBrittleLines.o" "MaterialCaskFootCore1.i1";
connectAttr "MaterialCaskFootLips.ocr" "MaterialCaskFootCore2.i1";
connectAttr "MaterialCaskFootFinalTooth.ocr" "MaterialCaskFootCore3.i1";
connectAttr "MaterialCaskFootUnseated0.o" "MaterialCaskFootUnseated.i1[0]";
connectAttr "MaterialCaskFootUnseated1.o" "MaterialCaskFootUnseated.i1[1]";
connectAttr "MaterialCaskFootUnseated2.o" "MaterialCaskFootUnseated.i1[2]";
connectAttr "MaterialCaskFootUnseated3.o" "MaterialCaskFootUnseated.i1[3]";
connectAttr "MaterialCaskFootLips.ocr" "MaterialCaskFootUnseated0.i1";
connectAttr "MaterialCaskFootBrittleLines.o" "MaterialCaskFootUnseated1.i1";
connectAttr "MaterialCaskFootWoodRuns.ocr" "MaterialCaskFootUnseated2.i1";
connectAttr "MaterialCaskFootFinalTooth.ocr" "MaterialCaskFootUnseated3.i1";
connectAttr "MaterialCaskFootPoles0.o" "MaterialCaskFootPoles.i1[0]";
connectAttr "MaterialCaskFootPoles1.o" "MaterialCaskFootPoles.i1[1]";
connectAttr "MaterialCaskFootPoles2.o" "MaterialCaskFootPoles.i1[2]";
connectAttr "MaterialCaskFootLips.ocr" "MaterialCaskFootPoles0.i1";
connectAttr "MaterialCaskFootFinalTooth.ocr" "MaterialCaskFootPoles1.i1";
connectAttr "MaterialCaskFootKnotRotation.ocr" "MaterialCaskFootPoles2.i1";
connectAttr "MaterialCaskFootOldBoard0.o" "MaterialCaskFootOldBoard.i1[0]";
connectAttr "MaterialCaskFootCarpentry.o1" "MaterialCaskFootOldBoard0.i1";
connectAttr "MaterialCaskFootFibres0.o" "MaterialCaskFootFibres.i1[0]";
connectAttr "MaterialCaskFootFibres1.o" "MaterialCaskFootFibres.i1[1]";
connectAttr "MaterialCaskFootCarpentry.o1" "MaterialCaskFootFibres0.i1";
connectAttr "MaterialCaskFootFinalTooth.ocr" "MaterialCaskFootFibres1.i1";
connectAttr "MaterialCaskFootStainDifference0.o" "MaterialCaskFootStainDifference.i1[0]"
		;
connectAttr "MaterialCaskFootStainDifference1.o" "MaterialCaskFootStainDifference.i1[1]"
		;
connectAttr "MaterialCaskFootCore.o1" "MaterialCaskFootStainDifference0.i1";
connectAttr "MaterialCaskFootOldBoard.o1" "MaterialCaskFootStainDifference1.i1";
connectAttr "MaterialCaskFootStainDifference.o1" "MaterialCaskFootStainAmount.i1"
		;
connectAttr "MaterialCaskFootDisintegrated.ocr" "MaterialCaskFootStainAmount.i2"
		;
connectAttr "MaterialCaskFootStain0.o" "MaterialCaskFootStain.i1[0]";
connectAttr "MaterialCaskFootStain1.o" "MaterialCaskFootStain.i1[1]";
connectAttr "MaterialCaskFootOldBoard.o1" "MaterialCaskFootStain0.i1";
connectAttr "MaterialCaskFootStainAmount.o" "MaterialCaskFootStain1.i1";
connectAttr "MaterialCaskFootFibrousDamageDifference0.o" "MaterialCaskFootFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialCaskFootFibrousDamageDifference1.o" "MaterialCaskFootFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialCaskFootUnseated.o1" "MaterialCaskFootFibrousDamageDifference0.i1"
		;
connectAttr "MaterialCaskFootFibres.o1" "MaterialCaskFootFibrousDamageDifference1.i1"
		;
connectAttr "MaterialCaskFootFibrousDamageDifference.o1" "MaterialCaskFootFibrousDamageAmount.i1"
		;
connectAttr "MaterialCaskFootDisintegrated.ocr" "MaterialCaskFootFibrousDamageAmount.i2"
		;
connectAttr "MaterialCaskFootFibrousDamage0.o" "MaterialCaskFootFibrousDamage.i1[0]"
		;
connectAttr "MaterialCaskFootFibrousDamage1.o" "MaterialCaskFootFibrousDamage.i1[1]"
		;
connectAttr "MaterialCaskFootFibres.o1" "MaterialCaskFootFibrousDamage0.i1";
connectAttr "MaterialCaskFootFibrousDamageAmount.o" "MaterialCaskFootFibrousDamage1.i1"
		;
connectAttr "MaterialCaskFootLossOfFinishDifference0.o" "MaterialCaskFootLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialCaskFootLossOfFinishDifference1.o" "MaterialCaskFootLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialCaskFootPoles.o1" "MaterialCaskFootLossOfFinishDifference0.i1"
		;
connectAttr "MaterialCaskFootCarpentry.o1" "MaterialCaskFootLossOfFinishDifference1.i1"
		;
connectAttr "MaterialCaskFootLossOfFinishDifference.o1" "MaterialCaskFootLossOfFinishAmount.i1"
		;
connectAttr "MaterialCaskFootDisintegrated.ocr" "MaterialCaskFootLossOfFinishAmount.i2"
		;
connectAttr "MaterialCaskFootLossOfFinish0.o" "MaterialCaskFootLossOfFinish.i1[0]"
		;
connectAttr "MaterialCaskFootLossOfFinish1.o" "MaterialCaskFootLossOfFinish.i1[1]"
		;
connectAttr "MaterialCaskFootCarpentry.o1" "MaterialCaskFootLossOfFinish0.i1";
connectAttr "MaterialCaskFootLossOfFinishAmount.o" "MaterialCaskFootLossOfFinish1.i1"
		;
connectAttr "MaterialCaskFootStain.o1" "MaterialCaskFootColourInputLimit.ipr";
connectAttr "MaterialCaskFootFibrousDamage.o1" "MaterialCaskFootReliefInputLimit.ipr"
		;
connectAttr "MaterialCaskFootLossOfFinish.o1" "MaterialCaskFootFinishInputLimit.ipr"
		;
connectAttr "MaterialCaskFootColourInputLimit.opr" "MaterialCaskFootBody.v";
connectAttr "MaterialCaskFootFinishInputLimit.opr" "MaterialCaskFootFinish.v";
connectAttr "MaterialCaskFootReliefInputLimit.opr" "MaterialCaskFootFieldSection.v"
		;
connectAttr "MaterialCaskFootBody.oc" "MaterialCaskFoot.base_color";
connectAttr "MaterialCaskFootFinish.ocr" "MaterialCaskFoot.specular_roughness";
connectAttr "MaterialCaskFootImpression.o" "MaterialCaskFoot.n";
connectAttr "MaterialCaskFootBody.oc" "MaterialCaskFoot.subsurface_color";
connectAttr "MaterialCaskFootFieldSection.ocr" "MaterialCaskFootImpression.bv";
connectAttr "MaterialCaskFoot.out" "MaterialCaskFootCasting.ss";
connectAttr "MaterialCaskFootCouponShape.iog" "MaterialCaskFootCasting.dsm" -na;
connectAttr "MaterialCaskFootCasting.msg" "materialInfo4.sg";
connectAttr "polyCube4.out" "polyBevel4.ip";
connectAttr "MaterialCaskFootCouponShape.wm" "polyBevel4.mp";
connectAttr "MaterialCaskFootFieldSection.ocr" "MaterialCaskFootRead.i1x";
connectAttr "MaterialCaskFootFinish.ocr" "MaterialCaskFootRead.i1y";
connectAttr "MaterialBleachedJoistBreadthFrame.o" "MaterialBleachedJoistBreadth.uv"
		;
connectAttr "MaterialBleachedJoistBreadthFrame.ofs" "MaterialBleachedJoistBreadth.fs"
		;
connectAttr "MaterialBleachedJoistLengthFrame.o" "MaterialBleachedJoistLength.uv"
		;
connectAttr "MaterialBleachedJoistLengthFrame.ofs" "MaterialBleachedJoistLength.fs"
		;
connectAttr "MaterialBleachedJoistColourCloudMatrix.o" "MaterialBleachedJoistColourCloud.uv"
		;
connectAttr "MaterialBleachedJoistColourCloudMatrix.ofs" "MaterialBleachedJoistColourCloud.fs"
		;
connectAttr "MaterialBleachedJoistVelourMatrix.o" "MaterialBleachedJoistVelour.uv"
		;
connectAttr "MaterialBleachedJoistVelourMatrix.ofs" "MaterialBleachedJoistVelour.fs"
		;
connectAttr "MaterialBleachedJoistFinalToothMatrix.o" "MaterialBleachedJoistFinalTooth.uv"
		;
connectAttr "MaterialBleachedJoistFinalToothMatrix.ofs" "MaterialBleachedJoistFinalTooth.fs"
		;
connectAttr "MaterialBleachedJoistWoodRunsMatrix.o" "MaterialBleachedJoistWoodRuns.uv"
		;
connectAttr "MaterialBleachedJoistWoodRunsMatrix.ofs" "MaterialBleachedJoistWoodRuns.fs"
		;
connectAttr "MaterialBleachedJoistSkipsMatrix.o" "MaterialBleachedJoistSkips.uv"
		;
connectAttr "MaterialBleachedJoistSkipsMatrix.ofs" "MaterialBleachedJoistSkips.fs"
		;
connectAttr "MaterialBleachedJoistKnotRotationMatrix.o" "MaterialBleachedJoistKnotRotation.uv"
		;
connectAttr "MaterialBleachedJoistKnotRotationMatrix.ofs" "MaterialBleachedJoistKnotRotation.fs"
		;
connectAttr "MaterialBleachedJoistVerticalWander0.o" "MaterialBleachedJoistVerticalWander.i1[0]"
		;
connectAttr "MaterialBleachedJoistVerticalWander1.o" "MaterialBleachedJoistVerticalWander.i1[1]"
		;
connectAttr "MaterialBleachedJoistVerticalWander2.o" "MaterialBleachedJoistVerticalWander.i1[2]"
		;
connectAttr "MaterialBleachedJoistBreadth.ocr" "MaterialBleachedJoistVerticalWander0.i1"
		;
connectAttr "MaterialBleachedJoistKnotRotation.ocr" "MaterialBleachedJoistVerticalWander1.i1"
		;
connectAttr "MaterialBleachedJoistSkips.ocr" "MaterialBleachedJoistVerticalWander2.i1"
		;
connectAttr "MaterialBleachedJoistCrossBreak0.o" "MaterialBleachedJoistCrossBreak.i1[0]"
		;
connectAttr "MaterialBleachedJoistCrossBreak1.o" "MaterialBleachedJoistCrossBreak.i1[1]"
		;
connectAttr "MaterialBleachedJoistCrossBreak2.o" "MaterialBleachedJoistCrossBreak.i1[2]"
		;
connectAttr "MaterialBleachedJoistLength.ocr" "MaterialBleachedJoistCrossBreak0.i1"
		;
connectAttr "MaterialBleachedJoistColourCloud.ocr" "MaterialBleachedJoistCrossBreak1.i1"
		;
connectAttr "MaterialBleachedJoistWoodRuns.ocr" "MaterialBleachedJoistCrossBreak2.i1"
		;
connectAttr "MaterialBleachedJoistVerticalWander.o1" "MaterialBleachedJoistEarlywoodLimit.ipr"
		;
connectAttr "MaterialBleachedJoistEarlywoodLimit.opr" "MaterialBleachedJoistEarlywood.v"
		;
connectAttr "MaterialBleachedJoistSoftPatchX0.o" "MaterialBleachedJoistSoftPatchX.i1[0]"
		;
connectAttr "MaterialBleachedJoistSoftPatchX1.o" "MaterialBleachedJoistSoftPatchX.i1[1]"
		;
connectAttr "MaterialBleachedJoistBreadth.ocr" "MaterialBleachedJoistSoftPatchX0.i1"
		;
connectAttr "MaterialBleachedJoistLength.ocr" "MaterialBleachedJoistSoftPatchX1.i1"
		;
connectAttr "MaterialBleachedJoistSoftPatchY0.o" "MaterialBleachedJoistSoftPatchY.i1[0]"
		;
connectAttr "MaterialBleachedJoistSoftPatchY1.o" "MaterialBleachedJoistSoftPatchY.i1[1]"
		;
connectAttr "MaterialBleachedJoistBreadth.ocr" "MaterialBleachedJoistSoftPatchY0.i1"
		;
connectAttr "MaterialBleachedJoistLength.ocr" "MaterialBleachedJoistSoftPatchY1.i1"
		;
connectAttr "MaterialBleachedJoistSoftPatchX.o1" "MaterialBleachedJoistSoftPatchUU.i1"
		;
connectAttr "MaterialBleachedJoistSoftPatchX.o1" "MaterialBleachedJoistSoftPatchUU.i2"
		;
connectAttr "MaterialBleachedJoistSoftPatchY.o1" "MaterialBleachedJoistSoftPatchVV.i1"
		;
connectAttr "MaterialBleachedJoistSoftPatchY.o1" "MaterialBleachedJoistSoftPatchVV.i2"
		;
connectAttr "MaterialBleachedJoistSoftPatchRadius0.o" "MaterialBleachedJoistSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialBleachedJoistSoftPatchRadius1.o" "MaterialBleachedJoistSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialBleachedJoistSoftPatchUU.o" "MaterialBleachedJoistSoftPatchRadius0.i1"
		;
connectAttr "MaterialBleachedJoistSoftPatchVV.o" "MaterialBleachedJoistSoftPatchRadius1.i1"
		;
connectAttr "MaterialBleachedJoistBoundary0.o" "MaterialBleachedJoistBoundary.i1[0]"
		;
connectAttr "MaterialBleachedJoistBoundary1.o" "MaterialBleachedJoistBoundary.i1[1]"
		;
connectAttr "MaterialBleachedJoistBoundary2.o" "MaterialBleachedJoistBoundary.i1[2]"
		;
connectAttr "MaterialBleachedJoistSoftPatchRadius.o1" "MaterialBleachedJoistBoundary0.i1"
		;
connectAttr "MaterialBleachedJoistColourCloud.ocr" "MaterialBleachedJoistBoundary1.i1"
		;
connectAttr "MaterialBleachedJoistVelour.ocr" "MaterialBleachedJoistBoundary2.i1"
		;
connectAttr "MaterialBleachedJoistBoundary.o1" "MaterialBleachedJoistDisintegratedLimit.ipr"
		;
connectAttr "MaterialBleachedJoistDisintegratedLimit.opr" "MaterialBleachedJoistDisintegrated.v"
		;
connectAttr "MaterialBleachedJoistCarpentry0.o" "MaterialBleachedJoistCarpentry.i1[0]"
		;
connectAttr "MaterialBleachedJoistCarpentry1.o" "MaterialBleachedJoistCarpentry.i1[1]"
		;
connectAttr "MaterialBleachedJoistCarpentry2.o" "MaterialBleachedJoistCarpentry.i1[2]"
		;
connectAttr "MaterialBleachedJoistCarpentry3.o" "MaterialBleachedJoistCarpentry.i1[3]"
		;
connectAttr "MaterialBleachedJoistWoodRuns.ocr" "MaterialBleachedJoistCarpentry0.i1"
		;
connectAttr "MaterialBleachedJoistEarlywood.ocr" "MaterialBleachedJoistCarpentry1.i1"
		;
connectAttr "MaterialBleachedJoistSkips.ocr" "MaterialBleachedJoistCarpentry2.i1"
		;
connectAttr "MaterialBleachedJoistColourCloud.ocr" "MaterialBleachedJoistCarpentry3.i1"
		;
connectAttr "MaterialBleachedJoistLongBundlesMatrix.o" "MaterialBleachedJoistLongBundles.uv"
		;
connectAttr "MaterialBleachedJoistLongBundlesMatrix.ofs" "MaterialBleachedJoistLongBundles.fs"
		;
connectAttr "MaterialBleachedJoistLongBundles.ocr" "MaterialBleachedJoistPithLimit.ipr"
		;
connectAttr "MaterialBleachedJoistPithLimit.opr" "MaterialBleachedJoistPith.v";
connectAttr "MaterialBleachedJoistPale0.o" "MaterialBleachedJoistPale.i1[0]";
connectAttr "MaterialBleachedJoistPale1.o" "MaterialBleachedJoistPale.i1[1]";
connectAttr "MaterialBleachedJoistPale2.o" "MaterialBleachedJoistPale.i1[2]";
connectAttr "MaterialBleachedJoistPale3.o" "MaterialBleachedJoistPale.i1[3]";
connectAttr "MaterialBleachedJoistColourCloud.ocr" "MaterialBleachedJoistPale0.i1"
		;
connectAttr "MaterialBleachedJoistPith.ocr" "MaterialBleachedJoistPale1.i1";
connectAttr "MaterialBleachedJoistSkips.ocr" "MaterialBleachedJoistPale2.i1";
connectAttr "MaterialBleachedJoistEarlywood.ocr" "MaterialBleachedJoistPale3.i1"
		;
connectAttr "MaterialBleachedJoistRaised0.o" "MaterialBleachedJoistRaised.i1[0]"
		;
connectAttr "MaterialBleachedJoistRaised1.o" "MaterialBleachedJoistRaised.i1[1]"
		;
connectAttr "MaterialBleachedJoistRaised2.o" "MaterialBleachedJoistRaised.i1[2]"
		;
connectAttr "MaterialBleachedJoistRaised3.o" "MaterialBleachedJoistRaised.i1[3]"
		;
connectAttr "MaterialBleachedJoistPith.ocr" "MaterialBleachedJoistRaised0.i1";
connectAttr "MaterialBleachedJoistSkips.ocr" "MaterialBleachedJoistRaised1.i1";
connectAttr "MaterialBleachedJoistEarlywood.ocr" "MaterialBleachedJoistRaised2.i1"
		;
connectAttr "MaterialBleachedJoistVelour.ocr" "MaterialBleachedJoistRaised3.i1";
connectAttr "MaterialBleachedJoistMatting0.o" "MaterialBleachedJoistMatting.i1[0]"
		;
connectAttr "MaterialBleachedJoistMatting1.o" "MaterialBleachedJoistMatting.i1[1]"
		;
connectAttr "MaterialBleachedJoistMatting2.o" "MaterialBleachedJoistMatting.i1[2]"
		;
connectAttr "MaterialBleachedJoistWoodRuns.ocr" "MaterialBleachedJoistMatting0.i1"
		;
connectAttr "MaterialBleachedJoistVelour.ocr" "MaterialBleachedJoistMatting1.i1"
		;
connectAttr "MaterialBleachedJoistFinalTooth.ocr" "MaterialBleachedJoistMatting2.i1"
		;
connectAttr "MaterialBleachedJoistOldBoard0.o" "MaterialBleachedJoistOldBoard.i1[0]"
		;
connectAttr "MaterialBleachedJoistCarpentry.o1" "MaterialBleachedJoistOldBoard0.i1"
		;
connectAttr "MaterialBleachedJoistFibres0.o" "MaterialBleachedJoistFibres.i1[0]"
		;
connectAttr "MaterialBleachedJoistFibres1.o" "MaterialBleachedJoistFibres.i1[1]"
		;
connectAttr "MaterialBleachedJoistCarpentry.o1" "MaterialBleachedJoistFibres0.i1"
		;
connectAttr "MaterialBleachedJoistFinalTooth.ocr" "MaterialBleachedJoistFibres1.i1"
		;
connectAttr "MaterialBleachedJoistStainDifference0.o" "MaterialBleachedJoistStainDifference.i1[0]"
		;
connectAttr "MaterialBleachedJoistStainDifference1.o" "MaterialBleachedJoistStainDifference.i1[1]"
		;
connectAttr "MaterialBleachedJoistPale.o1" "MaterialBleachedJoistStainDifference0.i1"
		;
connectAttr "MaterialBleachedJoistOldBoard.o1" "MaterialBleachedJoistStainDifference1.i1"
		;
connectAttr "MaterialBleachedJoistStainDifference.o1" "MaterialBleachedJoistStainAmount.i1"
		;
connectAttr "MaterialBleachedJoistDisintegrated.ocr" "MaterialBleachedJoistStainAmount.i2"
		;
connectAttr "MaterialBleachedJoistStain0.o" "MaterialBleachedJoistStain.i1[0]";
connectAttr "MaterialBleachedJoistStain1.o" "MaterialBleachedJoistStain.i1[1]";
connectAttr "MaterialBleachedJoistOldBoard.o1" "MaterialBleachedJoistStain0.i1";
connectAttr "MaterialBleachedJoistStainAmount.o" "MaterialBleachedJoistStain1.i1"
		;
connectAttr "MaterialBleachedJoistFibrousDamageDifference0.o" "MaterialBleachedJoistFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialBleachedJoistFibrousDamageDifference1.o" "MaterialBleachedJoistFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialBleachedJoistRaised.o1" "MaterialBleachedJoistFibrousDamageDifference0.i1"
		;
connectAttr "MaterialBleachedJoistFibres.o1" "MaterialBleachedJoistFibrousDamageDifference1.i1"
		;
connectAttr "MaterialBleachedJoistFibrousDamageDifference.o1" "MaterialBleachedJoistFibrousDamageAmount.i1"
		;
connectAttr "MaterialBleachedJoistDisintegrated.ocr" "MaterialBleachedJoistFibrousDamageAmount.i2"
		;
connectAttr "MaterialBleachedJoistFibrousDamage0.o" "MaterialBleachedJoistFibrousDamage.i1[0]"
		;
connectAttr "MaterialBleachedJoistFibrousDamage1.o" "MaterialBleachedJoistFibrousDamage.i1[1]"
		;
connectAttr "MaterialBleachedJoistFibres.o1" "MaterialBleachedJoistFibrousDamage0.i1"
		;
connectAttr "MaterialBleachedJoistFibrousDamageAmount.o" "MaterialBleachedJoistFibrousDamage1.i1"
		;
connectAttr "MaterialBleachedJoistLossOfFinishDifference0.o" "MaterialBleachedJoistLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialBleachedJoistLossOfFinishDifference1.o" "MaterialBleachedJoistLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialBleachedJoistMatting.o1" "MaterialBleachedJoistLossOfFinishDifference0.i1"
		;
connectAttr "MaterialBleachedJoistCarpentry.o1" "MaterialBleachedJoistLossOfFinishDifference1.i1"
		;
connectAttr "MaterialBleachedJoistLossOfFinishDifference.o1" "MaterialBleachedJoistLossOfFinishAmount.i1"
		;
connectAttr "MaterialBleachedJoistDisintegrated.ocr" "MaterialBleachedJoistLossOfFinishAmount.i2"
		;
connectAttr "MaterialBleachedJoistLossOfFinish0.o" "MaterialBleachedJoistLossOfFinish.i1[0]"
		;
connectAttr "MaterialBleachedJoistLossOfFinish1.o" "MaterialBleachedJoistLossOfFinish.i1[1]"
		;
connectAttr "MaterialBleachedJoistCarpentry.o1" "MaterialBleachedJoistLossOfFinish0.i1"
		;
connectAttr "MaterialBleachedJoistLossOfFinishAmount.o" "MaterialBleachedJoistLossOfFinish1.i1"
		;
connectAttr "MaterialBleachedJoistStain.o1" "MaterialBleachedJoistColourInputLimit.ipr"
		;
connectAttr "MaterialBleachedJoistFibrousDamage.o1" "MaterialBleachedJoistReliefInputLimit.ipr"
		;
connectAttr "MaterialBleachedJoistLossOfFinish.o1" "MaterialBleachedJoistFinishInputLimit.ipr"
		;
connectAttr "MaterialBleachedJoistColourInputLimit.opr" "MaterialBleachedJoistBody.v"
		;
connectAttr "MaterialBleachedJoistFinishInputLimit.opr" "MaterialBleachedJoistFinish.v"
		;
connectAttr "MaterialBleachedJoistReliefInputLimit.opr" "MaterialBleachedJoistFieldSection.v"
		;
connectAttr "MaterialBleachedJoistBody.oc" "MaterialBleachedJoist.base_color";
connectAttr "MaterialBleachedJoistFinish.ocr" "MaterialBleachedJoist.specular_roughness"
		;
connectAttr "MaterialBleachedJoistImpression.o" "MaterialBleachedJoist.n";
connectAttr "MaterialBleachedJoistBody.oc" "MaterialBleachedJoist.subsurface_color"
		;
connectAttr "MaterialBleachedJoistFieldSection.ocr" "MaterialBleachedJoistImpression.bv"
		;
connectAttr "MaterialBleachedJoist.out" "MaterialBleachedJoistCasting.ss";
connectAttr "MaterialBleachedJoistCouponShape.iog" "MaterialBleachedJoistCasting.dsm"
		 -na;
connectAttr "MaterialBleachedJoistCasting.msg" "materialInfo5.sg";
connectAttr "polyCube5.out" "polyBevel5.ip";
connectAttr "MaterialBleachedJoistCouponShape.wm" "polyBevel5.mp";
connectAttr "MaterialBleachedJoistFieldSection.ocr" "MaterialBleachedJoistRead.i1x"
		;
connectAttr "MaterialBleachedJoistFinish.ocr" "MaterialBleachedJoistRead.i1y";
connectAttr "MaterialPaleBeechBreadthFrame.o" "MaterialPaleBeechBreadth.uv";
connectAttr "MaterialPaleBeechBreadthFrame.ofs" "MaterialPaleBeechBreadth.fs";
connectAttr "MaterialPaleBeechLengthFrame.o" "MaterialPaleBeechLength.uv";
connectAttr "MaterialPaleBeechLengthFrame.ofs" "MaterialPaleBeechLength.fs";
connectAttr "MaterialPaleBeechColourCloudMatrix.o" "MaterialPaleBeechColourCloud.uv"
		;
connectAttr "MaterialPaleBeechColourCloudMatrix.ofs" "MaterialPaleBeechColourCloud.fs"
		;
connectAttr "MaterialPaleBeechVelourMatrix.o" "MaterialPaleBeechVelour.uv";
connectAttr "MaterialPaleBeechVelourMatrix.ofs" "MaterialPaleBeechVelour.fs";
connectAttr "MaterialPaleBeechFinalToothMatrix.o" "MaterialPaleBeechFinalTooth.uv"
		;
connectAttr "MaterialPaleBeechFinalToothMatrix.ofs" "MaterialPaleBeechFinalTooth.fs"
		;
connectAttr "MaterialPaleBeechWoodRunsMatrix.o" "MaterialPaleBeechWoodRuns.uv";
connectAttr "MaterialPaleBeechWoodRunsMatrix.ofs" "MaterialPaleBeechWoodRuns.fs"
		;
connectAttr "MaterialPaleBeechSkipsMatrix.o" "MaterialPaleBeechSkips.uv";
connectAttr "MaterialPaleBeechSkipsMatrix.ofs" "MaterialPaleBeechSkips.fs";
connectAttr "MaterialPaleBeechKnotRotationMatrix.o" "MaterialPaleBeechKnotRotation.uv"
		;
connectAttr "MaterialPaleBeechKnotRotationMatrix.ofs" "MaterialPaleBeechKnotRotation.fs"
		;
connectAttr "MaterialPaleBeechVerticalWander0.o" "MaterialPaleBeechVerticalWander.i1[0]"
		;
connectAttr "MaterialPaleBeechVerticalWander1.o" "MaterialPaleBeechVerticalWander.i1[1]"
		;
connectAttr "MaterialPaleBeechVerticalWander2.o" "MaterialPaleBeechVerticalWander.i1[2]"
		;
connectAttr "MaterialPaleBeechBreadth.ocr" "MaterialPaleBeechVerticalWander0.i1"
		;
connectAttr "MaterialPaleBeechKnotRotation.ocr" "MaterialPaleBeechVerticalWander1.i1"
		;
connectAttr "MaterialPaleBeechSkips.ocr" "MaterialPaleBeechVerticalWander2.i1";
connectAttr "MaterialPaleBeechCrossBreak0.o" "MaterialPaleBeechCrossBreak.i1[0]"
		;
connectAttr "MaterialPaleBeechCrossBreak1.o" "MaterialPaleBeechCrossBreak.i1[1]"
		;
connectAttr "MaterialPaleBeechCrossBreak2.o" "MaterialPaleBeechCrossBreak.i1[2]"
		;
connectAttr "MaterialPaleBeechLength.ocr" "MaterialPaleBeechCrossBreak0.i1";
connectAttr "MaterialPaleBeechColourCloud.ocr" "MaterialPaleBeechCrossBreak1.i1"
		;
connectAttr "MaterialPaleBeechWoodRuns.ocr" "MaterialPaleBeechCrossBreak2.i1";
connectAttr "MaterialPaleBeechVerticalWander.o1" "MaterialPaleBeechEarlywoodLimit.ipr"
		;
connectAttr "MaterialPaleBeechEarlywoodLimit.opr" "MaterialPaleBeechEarlywood.v"
		;
connectAttr "MaterialPaleBeechSoftPatchX0.o" "MaterialPaleBeechSoftPatchX.i1[0]"
		;
connectAttr "MaterialPaleBeechSoftPatchX1.o" "MaterialPaleBeechSoftPatchX.i1[1]"
		;
connectAttr "MaterialPaleBeechBreadth.ocr" "MaterialPaleBeechSoftPatchX0.i1";
connectAttr "MaterialPaleBeechLength.ocr" "MaterialPaleBeechSoftPatchX1.i1";
connectAttr "MaterialPaleBeechSoftPatchY0.o" "MaterialPaleBeechSoftPatchY.i1[0]"
		;
connectAttr "MaterialPaleBeechSoftPatchY1.o" "MaterialPaleBeechSoftPatchY.i1[1]"
		;
connectAttr "MaterialPaleBeechBreadth.ocr" "MaterialPaleBeechSoftPatchY0.i1";
connectAttr "MaterialPaleBeechLength.ocr" "MaterialPaleBeechSoftPatchY1.i1";
connectAttr "MaterialPaleBeechSoftPatchX.o1" "MaterialPaleBeechSoftPatchUU.i1";
connectAttr "MaterialPaleBeechSoftPatchX.o1" "MaterialPaleBeechSoftPatchUU.i2";
connectAttr "MaterialPaleBeechSoftPatchY.o1" "MaterialPaleBeechSoftPatchVV.i1";
connectAttr "MaterialPaleBeechSoftPatchY.o1" "MaterialPaleBeechSoftPatchVV.i2";
connectAttr "MaterialPaleBeechSoftPatchRadius0.o" "MaterialPaleBeechSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialPaleBeechSoftPatchRadius1.o" "MaterialPaleBeechSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialPaleBeechSoftPatchUU.o" "MaterialPaleBeechSoftPatchRadius0.i1"
		;
connectAttr "MaterialPaleBeechSoftPatchVV.o" "MaterialPaleBeechSoftPatchRadius1.i1"
		;
connectAttr "MaterialPaleBeechBoundary0.o" "MaterialPaleBeechBoundary.i1[0]";
connectAttr "MaterialPaleBeechBoundary1.o" "MaterialPaleBeechBoundary.i1[1]";
connectAttr "MaterialPaleBeechBoundary2.o" "MaterialPaleBeechBoundary.i1[2]";
connectAttr "MaterialPaleBeechSoftPatchRadius.o1" "MaterialPaleBeechBoundary0.i1"
		;
connectAttr "MaterialPaleBeechColourCloud.ocr" "MaterialPaleBeechBoundary1.i1";
connectAttr "MaterialPaleBeechVelour.ocr" "MaterialPaleBeechBoundary2.i1";
connectAttr "MaterialPaleBeechBoundary.o1" "MaterialPaleBeechDisintegratedLimit.ipr"
		;
connectAttr "MaterialPaleBeechDisintegratedLimit.opr" "MaterialPaleBeechDisintegrated.v"
		;
connectAttr "MaterialPaleBeechCarpentry0.o" "MaterialPaleBeechCarpentry.i1[0]";
connectAttr "MaterialPaleBeechCarpentry1.o" "MaterialPaleBeechCarpentry.i1[1]";
connectAttr "MaterialPaleBeechCarpentry2.o" "MaterialPaleBeechCarpentry.i1[2]";
connectAttr "MaterialPaleBeechCarpentry3.o" "MaterialPaleBeechCarpentry.i1[3]";
connectAttr "MaterialPaleBeechWoodRuns.ocr" "MaterialPaleBeechCarpentry0.i1";
connectAttr "MaterialPaleBeechEarlywood.ocr" "MaterialPaleBeechCarpentry1.i1";
connectAttr "MaterialPaleBeechSkips.ocr" "MaterialPaleBeechCarpentry2.i1";
connectAttr "MaterialPaleBeechColourCloud.ocr" "MaterialPaleBeechCarpentry3.i1";
connectAttr "MaterialPaleBeechLongBundlesMatrix.o" "MaterialPaleBeechLongBundles.uv"
		;
connectAttr "MaterialPaleBeechLongBundlesMatrix.ofs" "MaterialPaleBeechLongBundles.fs"
		;
connectAttr "MaterialPaleBeechLongBundles.ocr" "MaterialPaleBeechPithLimit.ipr";
connectAttr "MaterialPaleBeechPithLimit.opr" "MaterialPaleBeechPith.v";
connectAttr "MaterialPaleBeechPale0.o" "MaterialPaleBeechPale.i1[0]";
connectAttr "MaterialPaleBeechPale1.o" "MaterialPaleBeechPale.i1[1]";
connectAttr "MaterialPaleBeechPale2.o" "MaterialPaleBeechPale.i1[2]";
connectAttr "MaterialPaleBeechPale3.o" "MaterialPaleBeechPale.i1[3]";
connectAttr "MaterialPaleBeechColourCloud.ocr" "MaterialPaleBeechPale0.i1";
connectAttr "MaterialPaleBeechPith.ocr" "MaterialPaleBeechPale1.i1";
connectAttr "MaterialPaleBeechSkips.ocr" "MaterialPaleBeechPale2.i1";
connectAttr "MaterialPaleBeechEarlywood.ocr" "MaterialPaleBeechPale3.i1";
connectAttr "MaterialPaleBeechRaised0.o" "MaterialPaleBeechRaised.i1[0]";
connectAttr "MaterialPaleBeechRaised1.o" "MaterialPaleBeechRaised.i1[1]";
connectAttr "MaterialPaleBeechRaised2.o" "MaterialPaleBeechRaised.i1[2]";
connectAttr "MaterialPaleBeechRaised3.o" "MaterialPaleBeechRaised.i1[3]";
connectAttr "MaterialPaleBeechPith.ocr" "MaterialPaleBeechRaised0.i1";
connectAttr "MaterialPaleBeechSkips.ocr" "MaterialPaleBeechRaised1.i1";
connectAttr "MaterialPaleBeechEarlywood.ocr" "MaterialPaleBeechRaised2.i1";
connectAttr "MaterialPaleBeechVelour.ocr" "MaterialPaleBeechRaised3.i1";
connectAttr "MaterialPaleBeechMatting0.o" "MaterialPaleBeechMatting.i1[0]";
connectAttr "MaterialPaleBeechMatting1.o" "MaterialPaleBeechMatting.i1[1]";
connectAttr "MaterialPaleBeechMatting2.o" "MaterialPaleBeechMatting.i1[2]";
connectAttr "MaterialPaleBeechWoodRuns.ocr" "MaterialPaleBeechMatting0.i1";
connectAttr "MaterialPaleBeechVelour.ocr" "MaterialPaleBeechMatting1.i1";
connectAttr "MaterialPaleBeechFinalTooth.ocr" "MaterialPaleBeechMatting2.i1";
connectAttr "MaterialPaleBeechOldBoard0.o" "MaterialPaleBeechOldBoard.i1[0]";
connectAttr "MaterialPaleBeechCarpentry.o1" "MaterialPaleBeechOldBoard0.i1";
connectAttr "MaterialPaleBeechFibres0.o" "MaterialPaleBeechFibres.i1[0]";
connectAttr "MaterialPaleBeechFibres1.o" "MaterialPaleBeechFibres.i1[1]";
connectAttr "MaterialPaleBeechCarpentry.o1" "MaterialPaleBeechFibres0.i1";
connectAttr "MaterialPaleBeechFinalTooth.ocr" "MaterialPaleBeechFibres1.i1";
connectAttr "MaterialPaleBeechStainDifference0.o" "MaterialPaleBeechStainDifference.i1[0]"
		;
connectAttr "MaterialPaleBeechStainDifference1.o" "MaterialPaleBeechStainDifference.i1[1]"
		;
connectAttr "MaterialPaleBeechPale.o1" "MaterialPaleBeechStainDifference0.i1";
connectAttr "MaterialPaleBeechOldBoard.o1" "MaterialPaleBeechStainDifference1.i1"
		;
connectAttr "MaterialPaleBeechStainDifference.o1" "MaterialPaleBeechStainAmount.i1"
		;
connectAttr "MaterialPaleBeechDisintegrated.ocr" "MaterialPaleBeechStainAmount.i2"
		;
connectAttr "MaterialPaleBeechStain0.o" "MaterialPaleBeechStain.i1[0]";
connectAttr "MaterialPaleBeechStain1.o" "MaterialPaleBeechStain.i1[1]";
connectAttr "MaterialPaleBeechOldBoard.o1" "MaterialPaleBeechStain0.i1";
connectAttr "MaterialPaleBeechStainAmount.o" "MaterialPaleBeechStain1.i1";
connectAttr "MaterialPaleBeechFibrousDamageDifference0.o" "MaterialPaleBeechFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialPaleBeechFibrousDamageDifference1.o" "MaterialPaleBeechFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialPaleBeechRaised.o1" "MaterialPaleBeechFibrousDamageDifference0.i1"
		;
connectAttr "MaterialPaleBeechFibres.o1" "MaterialPaleBeechFibrousDamageDifference1.i1"
		;
connectAttr "MaterialPaleBeechFibrousDamageDifference.o1" "MaterialPaleBeechFibrousDamageAmount.i1"
		;
connectAttr "MaterialPaleBeechDisintegrated.ocr" "MaterialPaleBeechFibrousDamageAmount.i2"
		;
connectAttr "MaterialPaleBeechFibrousDamage0.o" "MaterialPaleBeechFibrousDamage.i1[0]"
		;
connectAttr "MaterialPaleBeechFibrousDamage1.o" "MaterialPaleBeechFibrousDamage.i1[1]"
		;
connectAttr "MaterialPaleBeechFibres.o1" "MaterialPaleBeechFibrousDamage0.i1";
connectAttr "MaterialPaleBeechFibrousDamageAmount.o" "MaterialPaleBeechFibrousDamage1.i1"
		;
connectAttr "MaterialPaleBeechLossOfFinishDifference0.o" "MaterialPaleBeechLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialPaleBeechLossOfFinishDifference1.o" "MaterialPaleBeechLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialPaleBeechMatting.o1" "MaterialPaleBeechLossOfFinishDifference0.i1"
		;
connectAttr "MaterialPaleBeechCarpentry.o1" "MaterialPaleBeechLossOfFinishDifference1.i1"
		;
connectAttr "MaterialPaleBeechLossOfFinishDifference.o1" "MaterialPaleBeechLossOfFinishAmount.i1"
		;
connectAttr "MaterialPaleBeechDisintegrated.ocr" "MaterialPaleBeechLossOfFinishAmount.i2"
		;
connectAttr "MaterialPaleBeechLossOfFinish0.o" "MaterialPaleBeechLossOfFinish.i1[0]"
		;
connectAttr "MaterialPaleBeechLossOfFinish1.o" "MaterialPaleBeechLossOfFinish.i1[1]"
		;
connectAttr "MaterialPaleBeechCarpentry.o1" "MaterialPaleBeechLossOfFinish0.i1";
connectAttr "MaterialPaleBeechLossOfFinishAmount.o" "MaterialPaleBeechLossOfFinish1.i1"
		;
connectAttr "MaterialPaleBeechStain.o1" "MaterialPaleBeechColourInputLimit.ipr";
connectAttr "MaterialPaleBeechFibrousDamage.o1" "MaterialPaleBeechReliefInputLimit.ipr"
		;
connectAttr "MaterialPaleBeechLossOfFinish.o1" "MaterialPaleBeechFinishInputLimit.ipr"
		;
connectAttr "MaterialPaleBeechColourInputLimit.opr" "MaterialPaleBeechBody.v";
connectAttr "MaterialPaleBeechFinishInputLimit.opr" "MaterialPaleBeechFinish.v";
connectAttr "MaterialPaleBeechReliefInputLimit.opr" "MaterialPaleBeechFieldSection.v"
		;
connectAttr "MaterialPaleBeechBody.oc" "MaterialPaleBeech.base_color";
connectAttr "MaterialPaleBeechFinish.ocr" "MaterialPaleBeech.specular_roughness"
		;
connectAttr "MaterialPaleBeechImpression.o" "MaterialPaleBeech.n";
connectAttr "MaterialPaleBeechBody.oc" "MaterialPaleBeech.subsurface_color";
connectAttr "MaterialPaleBeechFieldSection.ocr" "MaterialPaleBeechImpression.bv"
		;
connectAttr "MaterialPaleBeech.out" "MaterialPaleBeechCasting.ss";
connectAttr "MaterialPaleBeechCouponShape.iog" "MaterialPaleBeechCasting.dsm" -na
		;
connectAttr "MaterialPaleBeechCasting.msg" "materialInfo6.sg";
connectAttr "polyCube6.out" "polyBevel6.ip";
connectAttr "MaterialPaleBeechCouponShape.wm" "polyBevel6.mp";
connectAttr "MaterialPaleBeechFieldSection.ocr" "MaterialPaleBeechRead.i1x";
connectAttr "MaterialPaleBeechFinish.ocr" "MaterialPaleBeechRead.i1y";
connectAttr "MaterialBastRagBreadthFrame.o" "MaterialBastRagBreadth.uv";
connectAttr "MaterialBastRagBreadthFrame.ofs" "MaterialBastRagBreadth.fs";
connectAttr "MaterialBastRagLengthFrame.o" "MaterialBastRagLength.uv";
connectAttr "MaterialBastRagLengthFrame.ofs" "MaterialBastRagLength.fs";
connectAttr "MaterialBastRagColourCloudMatrix.o" "MaterialBastRagColourCloud.uv"
		;
connectAttr "MaterialBastRagColourCloudMatrix.ofs" "MaterialBastRagColourCloud.fs"
		;
connectAttr "MaterialBastRagVelourMatrix.o" "MaterialBastRagVelour.uv";
connectAttr "MaterialBastRagVelourMatrix.ofs" "MaterialBastRagVelour.fs";
connectAttr "MaterialBastRagFinalToothMatrix.o" "MaterialBastRagFinalTooth.uv";
connectAttr "MaterialBastRagFinalToothMatrix.ofs" "MaterialBastRagFinalTooth.fs"
		;
connectAttr "MaterialBastRagWoodRunsMatrix.o" "MaterialBastRagWoodRuns.uv";
connectAttr "MaterialBastRagWoodRunsMatrix.ofs" "MaterialBastRagWoodRuns.fs";
connectAttr "MaterialBastRagSkipsMatrix.o" "MaterialBastRagSkips.uv";
connectAttr "MaterialBastRagSkipsMatrix.ofs" "MaterialBastRagSkips.fs";
connectAttr "MaterialBastRagKnotRotationMatrix.o" "MaterialBastRagKnotRotation.uv"
		;
connectAttr "MaterialBastRagKnotRotationMatrix.ofs" "MaterialBastRagKnotRotation.fs"
		;
connectAttr "MaterialBastRagVerticalWander0.o" "MaterialBastRagVerticalWander.i1[0]"
		;
connectAttr "MaterialBastRagVerticalWander1.o" "MaterialBastRagVerticalWander.i1[1]"
		;
connectAttr "MaterialBastRagVerticalWander2.o" "MaterialBastRagVerticalWander.i1[2]"
		;
connectAttr "MaterialBastRagBreadth.ocr" "MaterialBastRagVerticalWander0.i1";
connectAttr "MaterialBastRagKnotRotation.ocr" "MaterialBastRagVerticalWander1.i1"
		;
connectAttr "MaterialBastRagSkips.ocr" "MaterialBastRagVerticalWander2.i1";
connectAttr "MaterialBastRagCrossBreak0.o" "MaterialBastRagCrossBreak.i1[0]";
connectAttr "MaterialBastRagCrossBreak1.o" "MaterialBastRagCrossBreak.i1[1]";
connectAttr "MaterialBastRagCrossBreak2.o" "MaterialBastRagCrossBreak.i1[2]";
connectAttr "MaterialBastRagLength.ocr" "MaterialBastRagCrossBreak0.i1";
connectAttr "MaterialBastRagColourCloud.ocr" "MaterialBastRagCrossBreak1.i1";
connectAttr "MaterialBastRagWoodRuns.ocr" "MaterialBastRagCrossBreak2.i1";
connectAttr "MaterialBastRagVerticalWander.o1" "MaterialBastRagEarlywoodLimit.ipr"
		;
connectAttr "MaterialBastRagEarlywoodLimit.opr" "MaterialBastRagEarlywood.v";
connectAttr "MaterialBastRagSoftPatchX0.o" "MaterialBastRagSoftPatchX.i1[0]";
connectAttr "MaterialBastRagSoftPatchX1.o" "MaterialBastRagSoftPatchX.i1[1]";
connectAttr "MaterialBastRagBreadth.ocr" "MaterialBastRagSoftPatchX0.i1";
connectAttr "MaterialBastRagLength.ocr" "MaterialBastRagSoftPatchX1.i1";
connectAttr "MaterialBastRagSoftPatchY0.o" "MaterialBastRagSoftPatchY.i1[0]";
connectAttr "MaterialBastRagSoftPatchY1.o" "MaterialBastRagSoftPatchY.i1[1]";
connectAttr "MaterialBastRagBreadth.ocr" "MaterialBastRagSoftPatchY0.i1";
connectAttr "MaterialBastRagLength.ocr" "MaterialBastRagSoftPatchY1.i1";
connectAttr "MaterialBastRagSoftPatchX.o1" "MaterialBastRagSoftPatchUU.i1";
connectAttr "MaterialBastRagSoftPatchX.o1" "MaterialBastRagSoftPatchUU.i2";
connectAttr "MaterialBastRagSoftPatchY.o1" "MaterialBastRagSoftPatchVV.i1";
connectAttr "MaterialBastRagSoftPatchY.o1" "MaterialBastRagSoftPatchVV.i2";
connectAttr "MaterialBastRagSoftPatchRadius0.o" "MaterialBastRagSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialBastRagSoftPatchRadius1.o" "MaterialBastRagSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialBastRagSoftPatchUU.o" "MaterialBastRagSoftPatchRadius0.i1";
connectAttr "MaterialBastRagSoftPatchVV.o" "MaterialBastRagSoftPatchRadius1.i1";
connectAttr "MaterialBastRagBoundary0.o" "MaterialBastRagBoundary.i1[0]";
connectAttr "MaterialBastRagBoundary1.o" "MaterialBastRagBoundary.i1[1]";
connectAttr "MaterialBastRagBoundary2.o" "MaterialBastRagBoundary.i1[2]";
connectAttr "MaterialBastRagSoftPatchRadius.o1" "MaterialBastRagBoundary0.i1";
connectAttr "MaterialBastRagColourCloud.ocr" "MaterialBastRagBoundary1.i1";
connectAttr "MaterialBastRagVelour.ocr" "MaterialBastRagBoundary2.i1";
connectAttr "MaterialBastRagBoundary.o1" "MaterialBastRagDisintegratedLimit.ipr"
		;
connectAttr "MaterialBastRagDisintegratedLimit.opr" "MaterialBastRagDisintegrated.v"
		;
connectAttr "MaterialBastRagCarpentry0.o" "MaterialBastRagCarpentry.i1[0]";
connectAttr "MaterialBastRagCarpentry1.o" "MaterialBastRagCarpentry.i1[1]";
connectAttr "MaterialBastRagCarpentry2.o" "MaterialBastRagCarpentry.i1[2]";
connectAttr "MaterialBastRagCarpentry3.o" "MaterialBastRagCarpentry.i1[3]";
connectAttr "MaterialBastRagWoodRuns.ocr" "MaterialBastRagCarpentry0.i1";
connectAttr "MaterialBastRagEarlywood.ocr" "MaterialBastRagCarpentry1.i1";
connectAttr "MaterialBastRagSkips.ocr" "MaterialBastRagCarpentry2.i1";
connectAttr "MaterialBastRagColourCloud.ocr" "MaterialBastRagCarpentry3.i1";
connectAttr "MaterialBastRagLongBundlesMatrix.o" "MaterialBastRagLongBundles.uv"
		;
connectAttr "MaterialBastRagLongBundlesMatrix.ofs" "MaterialBastRagLongBundles.fs"
		;
connectAttr "MaterialBastRagLongBundles.ocr" "MaterialBastRagPithLimit.ipr";
connectAttr "MaterialBastRagPithLimit.opr" "MaterialBastRagPith.v";
connectAttr "MaterialBastRagPale0.o" "MaterialBastRagPale.i1[0]";
connectAttr "MaterialBastRagPale1.o" "MaterialBastRagPale.i1[1]";
connectAttr "MaterialBastRagPale2.o" "MaterialBastRagPale.i1[2]";
connectAttr "MaterialBastRagPale3.o" "MaterialBastRagPale.i1[3]";
connectAttr "MaterialBastRagColourCloud.ocr" "MaterialBastRagPale0.i1";
connectAttr "MaterialBastRagPith.ocr" "MaterialBastRagPale1.i1";
connectAttr "MaterialBastRagSkips.ocr" "MaterialBastRagPale2.i1";
connectAttr "MaterialBastRagEarlywood.ocr" "MaterialBastRagPale3.i1";
connectAttr "MaterialBastRagRaised0.o" "MaterialBastRagRaised.i1[0]";
connectAttr "MaterialBastRagRaised1.o" "MaterialBastRagRaised.i1[1]";
connectAttr "MaterialBastRagRaised2.o" "MaterialBastRagRaised.i1[2]";
connectAttr "MaterialBastRagRaised3.o" "MaterialBastRagRaised.i1[3]";
connectAttr "MaterialBastRagPith.ocr" "MaterialBastRagRaised0.i1";
connectAttr "MaterialBastRagSkips.ocr" "MaterialBastRagRaised1.i1";
connectAttr "MaterialBastRagEarlywood.ocr" "MaterialBastRagRaised2.i1";
connectAttr "MaterialBastRagVelour.ocr" "MaterialBastRagRaised3.i1";
connectAttr "MaterialBastRagMatting0.o" "MaterialBastRagMatting.i1[0]";
connectAttr "MaterialBastRagMatting1.o" "MaterialBastRagMatting.i1[1]";
connectAttr "MaterialBastRagMatting2.o" "MaterialBastRagMatting.i1[2]";
connectAttr "MaterialBastRagWoodRuns.ocr" "MaterialBastRagMatting0.i1";
connectAttr "MaterialBastRagVelour.ocr" "MaterialBastRagMatting1.i1";
connectAttr "MaterialBastRagFinalTooth.ocr" "MaterialBastRagMatting2.i1";
connectAttr "MaterialBastRagOldBoard0.o" "MaterialBastRagOldBoard.i1[0]";
connectAttr "MaterialBastRagCarpentry.o1" "MaterialBastRagOldBoard0.i1";
connectAttr "MaterialBastRagFibres0.o" "MaterialBastRagFibres.i1[0]";
connectAttr "MaterialBastRagFibres1.o" "MaterialBastRagFibres.i1[1]";
connectAttr "MaterialBastRagCarpentry.o1" "MaterialBastRagFibres0.i1";
connectAttr "MaterialBastRagFinalTooth.ocr" "MaterialBastRagFibres1.i1";
connectAttr "MaterialBastRagStainDifference0.o" "MaterialBastRagStainDifference.i1[0]"
		;
connectAttr "MaterialBastRagStainDifference1.o" "MaterialBastRagStainDifference.i1[1]"
		;
connectAttr "MaterialBastRagPale.o1" "MaterialBastRagStainDifference0.i1";
connectAttr "MaterialBastRagOldBoard.o1" "MaterialBastRagStainDifference1.i1";
connectAttr "MaterialBastRagStainDifference.o1" "MaterialBastRagStainAmount.i1";
connectAttr "MaterialBastRagDisintegrated.ocr" "MaterialBastRagStainAmount.i2";
connectAttr "MaterialBastRagStain0.o" "MaterialBastRagStain.i1[0]";
connectAttr "MaterialBastRagStain1.o" "MaterialBastRagStain.i1[1]";
connectAttr "MaterialBastRagOldBoard.o1" "MaterialBastRagStain0.i1";
connectAttr "MaterialBastRagStainAmount.o" "MaterialBastRagStain1.i1";
connectAttr "MaterialBastRagFibrousDamageDifference0.o" "MaterialBastRagFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialBastRagFibrousDamageDifference1.o" "MaterialBastRagFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialBastRagRaised.o1" "MaterialBastRagFibrousDamageDifference0.i1"
		;
connectAttr "MaterialBastRagFibres.o1" "MaterialBastRagFibrousDamageDifference1.i1"
		;
connectAttr "MaterialBastRagFibrousDamageDifference.o1" "MaterialBastRagFibrousDamageAmount.i1"
		;
connectAttr "MaterialBastRagDisintegrated.ocr" "MaterialBastRagFibrousDamageAmount.i2"
		;
connectAttr "MaterialBastRagFibrousDamage0.o" "MaterialBastRagFibrousDamage.i1[0]"
		;
connectAttr "MaterialBastRagFibrousDamage1.o" "MaterialBastRagFibrousDamage.i1[1]"
		;
connectAttr "MaterialBastRagFibres.o1" "MaterialBastRagFibrousDamage0.i1";
connectAttr "MaterialBastRagFibrousDamageAmount.o" "MaterialBastRagFibrousDamage1.i1"
		;
connectAttr "MaterialBastRagLossOfFinishDifference0.o" "MaterialBastRagLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialBastRagLossOfFinishDifference1.o" "MaterialBastRagLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialBastRagMatting.o1" "MaterialBastRagLossOfFinishDifference0.i1"
		;
connectAttr "MaterialBastRagCarpentry.o1" "MaterialBastRagLossOfFinishDifference1.i1"
		;
connectAttr "MaterialBastRagLossOfFinishDifference.o1" "MaterialBastRagLossOfFinishAmount.i1"
		;
connectAttr "MaterialBastRagDisintegrated.ocr" "MaterialBastRagLossOfFinishAmount.i2"
		;
connectAttr "MaterialBastRagLossOfFinish0.o" "MaterialBastRagLossOfFinish.i1[0]"
		;
connectAttr "MaterialBastRagLossOfFinish1.o" "MaterialBastRagLossOfFinish.i1[1]"
		;
connectAttr "MaterialBastRagCarpentry.o1" "MaterialBastRagLossOfFinish0.i1";
connectAttr "MaterialBastRagLossOfFinishAmount.o" "MaterialBastRagLossOfFinish1.i1"
		;
connectAttr "MaterialBastRagStain.o1" "MaterialBastRagColourInputLimit.ipr";
connectAttr "MaterialBastRagFibrousDamage.o1" "MaterialBastRagReliefInputLimit.ipr"
		;
connectAttr "MaterialBastRagLossOfFinish.o1" "MaterialBastRagFinishInputLimit.ipr"
		;
connectAttr "MaterialBastRagColourInputLimit.opr" "MaterialBastRagBody.v";
connectAttr "MaterialBastRagFinishInputLimit.opr" "MaterialBastRagFinish.v";
connectAttr "MaterialBastRagReliefInputLimit.opr" "MaterialBastRagFieldSection.v"
		;
connectAttr "MaterialBastRagBody.oc" "MaterialBastRag.base_color";
connectAttr "MaterialBastRagFinish.ocr" "MaterialBastRag.specular_roughness";
connectAttr "MaterialBastRagImpression.o" "MaterialBastRag.n";
connectAttr "MaterialBastRagBody.oc" "MaterialBastRag.subsurface_color";
connectAttr "MaterialBastRagFieldSection.ocr" "MaterialBastRagImpression.bv";
connectAttr "MaterialBastRag.out" "MaterialBastRagCasting.ss";
connectAttr "MaterialBastRagCouponShape.iog" "MaterialBastRagCasting.dsm" -na;
connectAttr "MaterialBastRagCasting.msg" "materialInfo7.sg";
connectAttr "polyCube7.out" "polyBevel7.ip";
connectAttr "MaterialBastRagCouponShape.wm" "polyBevel7.mp";
connectAttr "MaterialBastRagFieldSection.ocr" "MaterialBastRagRead.i1x";
connectAttr "MaterialBastRagFinish.ocr" "MaterialBastRagRead.i1y";
connectAttr "MaterialMapleLineBreadthFrame.o" "MaterialMapleLineBreadth.uv";
connectAttr "MaterialMapleLineBreadthFrame.ofs" "MaterialMapleLineBreadth.fs";
connectAttr "MaterialMapleLineLengthFrame.o" "MaterialMapleLineLength.uv";
connectAttr "MaterialMapleLineLengthFrame.ofs" "MaterialMapleLineLength.fs";
connectAttr "MaterialMapleLineColourCloudMatrix.o" "MaterialMapleLineColourCloud.uv"
		;
connectAttr "MaterialMapleLineColourCloudMatrix.ofs" "MaterialMapleLineColourCloud.fs"
		;
connectAttr "MaterialMapleLineVelourMatrix.o" "MaterialMapleLineVelour.uv";
connectAttr "MaterialMapleLineVelourMatrix.ofs" "MaterialMapleLineVelour.fs";
connectAttr "MaterialMapleLineFinalToothMatrix.o" "MaterialMapleLineFinalTooth.uv"
		;
connectAttr "MaterialMapleLineFinalToothMatrix.ofs" "MaterialMapleLineFinalTooth.fs"
		;
connectAttr "MaterialMapleLineWoodRunsMatrix.o" "MaterialMapleLineWoodRuns.uv";
connectAttr "MaterialMapleLineWoodRunsMatrix.ofs" "MaterialMapleLineWoodRuns.fs"
		;
connectAttr "MaterialMapleLineSkipsMatrix.o" "MaterialMapleLineSkips.uv";
connectAttr "MaterialMapleLineSkipsMatrix.ofs" "MaterialMapleLineSkips.fs";
connectAttr "MaterialMapleLineKnotRotationMatrix.o" "MaterialMapleLineKnotRotation.uv"
		;
connectAttr "MaterialMapleLineKnotRotationMatrix.ofs" "MaterialMapleLineKnotRotation.fs"
		;
connectAttr "MaterialMapleLineVerticalWander0.o" "MaterialMapleLineVerticalWander.i1[0]"
		;
connectAttr "MaterialMapleLineVerticalWander1.o" "MaterialMapleLineVerticalWander.i1[1]"
		;
connectAttr "MaterialMapleLineVerticalWander2.o" "MaterialMapleLineVerticalWander.i1[2]"
		;
connectAttr "MaterialMapleLineBreadth.ocr" "MaterialMapleLineVerticalWander0.i1"
		;
connectAttr "MaterialMapleLineKnotRotation.ocr" "MaterialMapleLineVerticalWander1.i1"
		;
connectAttr "MaterialMapleLineSkips.ocr" "MaterialMapleLineVerticalWander2.i1";
connectAttr "MaterialMapleLineCrossBreak0.o" "MaterialMapleLineCrossBreak.i1[0]"
		;
connectAttr "MaterialMapleLineCrossBreak1.o" "MaterialMapleLineCrossBreak.i1[1]"
		;
connectAttr "MaterialMapleLineCrossBreak2.o" "MaterialMapleLineCrossBreak.i1[2]"
		;
connectAttr "MaterialMapleLineLength.ocr" "MaterialMapleLineCrossBreak0.i1";
connectAttr "MaterialMapleLineColourCloud.ocr" "MaterialMapleLineCrossBreak1.i1"
		;
connectAttr "MaterialMapleLineWoodRuns.ocr" "MaterialMapleLineCrossBreak2.i1";
connectAttr "MaterialMapleLineVerticalWander.o1" "MaterialMapleLineEarlywoodLimit.ipr"
		;
connectAttr "MaterialMapleLineEarlywoodLimit.opr" "MaterialMapleLineEarlywood.v"
		;
connectAttr "MaterialMapleLineSoftPatchX0.o" "MaterialMapleLineSoftPatchX.i1[0]"
		;
connectAttr "MaterialMapleLineSoftPatchX1.o" "MaterialMapleLineSoftPatchX.i1[1]"
		;
connectAttr "MaterialMapleLineBreadth.ocr" "MaterialMapleLineSoftPatchX0.i1";
connectAttr "MaterialMapleLineLength.ocr" "MaterialMapleLineSoftPatchX1.i1";
connectAttr "MaterialMapleLineSoftPatchY0.o" "MaterialMapleLineSoftPatchY.i1[0]"
		;
connectAttr "MaterialMapleLineSoftPatchY1.o" "MaterialMapleLineSoftPatchY.i1[1]"
		;
connectAttr "MaterialMapleLineBreadth.ocr" "MaterialMapleLineSoftPatchY0.i1";
connectAttr "MaterialMapleLineLength.ocr" "MaterialMapleLineSoftPatchY1.i1";
connectAttr "MaterialMapleLineSoftPatchX.o1" "MaterialMapleLineSoftPatchUU.i1";
connectAttr "MaterialMapleLineSoftPatchX.o1" "MaterialMapleLineSoftPatchUU.i2";
connectAttr "MaterialMapleLineSoftPatchY.o1" "MaterialMapleLineSoftPatchVV.i1";
connectAttr "MaterialMapleLineSoftPatchY.o1" "MaterialMapleLineSoftPatchVV.i2";
connectAttr "MaterialMapleLineSoftPatchRadius0.o" "MaterialMapleLineSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialMapleLineSoftPatchRadius1.o" "MaterialMapleLineSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialMapleLineSoftPatchUU.o" "MaterialMapleLineSoftPatchRadius0.i1"
		;
connectAttr "MaterialMapleLineSoftPatchVV.o" "MaterialMapleLineSoftPatchRadius1.i1"
		;
connectAttr "MaterialMapleLineBoundary0.o" "MaterialMapleLineBoundary.i1[0]";
connectAttr "MaterialMapleLineBoundary1.o" "MaterialMapleLineBoundary.i1[1]";
connectAttr "MaterialMapleLineBoundary2.o" "MaterialMapleLineBoundary.i1[2]";
connectAttr "MaterialMapleLineSoftPatchRadius.o1" "MaterialMapleLineBoundary0.i1"
		;
connectAttr "MaterialMapleLineColourCloud.ocr" "MaterialMapleLineBoundary1.i1";
connectAttr "MaterialMapleLineVelour.ocr" "MaterialMapleLineBoundary2.i1";
connectAttr "MaterialMapleLineBoundary.o1" "MaterialMapleLineDisintegratedLimit.ipr"
		;
connectAttr "MaterialMapleLineDisintegratedLimit.opr" "MaterialMapleLineDisintegrated.v"
		;
connectAttr "MaterialMapleLineCarpentry0.o" "MaterialMapleLineCarpentry.i1[0]";
connectAttr "MaterialMapleLineCarpentry1.o" "MaterialMapleLineCarpentry.i1[1]";
connectAttr "MaterialMapleLineCarpentry2.o" "MaterialMapleLineCarpentry.i1[2]";
connectAttr "MaterialMapleLineCarpentry3.o" "MaterialMapleLineCarpentry.i1[3]";
connectAttr "MaterialMapleLineWoodRuns.ocr" "MaterialMapleLineCarpentry0.i1";
connectAttr "MaterialMapleLineEarlywood.ocr" "MaterialMapleLineCarpentry1.i1";
connectAttr "MaterialMapleLineSkips.ocr" "MaterialMapleLineCarpentry2.i1";
connectAttr "MaterialMapleLineColourCloud.ocr" "MaterialMapleLineCarpentry3.i1";
connectAttr "MaterialMapleLineTideMatrix.o" "MaterialMapleLineTide.uv";
connectAttr "MaterialMapleLineTideMatrix.ofs" "MaterialMapleLineTide.fs";
connectAttr "MaterialMapleLineIsolines0.o" "MaterialMapleLineIsolines.i1[0]";
connectAttr "MaterialMapleLineIsolines1.o" "MaterialMapleLineIsolines.i1[1]";
connectAttr "MaterialMapleLineIsolines2.o" "MaterialMapleLineIsolines.i1[2]";
connectAttr "MaterialMapleLineColourCloud.ocr" "MaterialMapleLineIsolines0.i1";
connectAttr "MaterialMapleLineTide.ocr" "MaterialMapleLineIsolines1.i1";
connectAttr "MaterialMapleLineKnotRotation.ocr" "MaterialMapleLineIsolines2.i1";
connectAttr "MaterialMapleLineIsolines.o1" "MaterialMapleLineBloomALimit.ipr";
connectAttr "MaterialMapleLineBloomALimit.opr" "MaterialMapleLineBloomA.v";
connectAttr "MaterialMapleLineIsolines.o1" "MaterialMapleLineBloomBLimit.ipr";
connectAttr "MaterialMapleLineBloomBLimit.opr" "MaterialMapleLineBloomB.v";
connectAttr "MaterialMapleLineIsolines.o1" "MaterialMapleLineBloomCLimit.ipr";
connectAttr "MaterialMapleLineBloomCLimit.opr" "MaterialMapleLineBloomC.v";
connectAttr "MaterialMapleLineBloomA.ocr" "MaterialMapleLineBoundaries.i[0]";
connectAttr "MaterialMapleLineBloomB.ocr" "MaterialMapleLineBoundaries.i[1]";
connectAttr "MaterialMapleLineBloomC.ocr" "MaterialMapleLineBoundaries.i[2]";
connectAttr "MaterialMapleLineIsolines.o1" "MaterialMapleLinePallorLimit.ipr";
connectAttr "MaterialMapleLinePallorLimit.opr" "MaterialMapleLinePallor.v";
connectAttr "MaterialMapleLineMark0.o" "MaterialMapleLineMark.i1[0]";
connectAttr "MaterialMapleLineMark1.o" "MaterialMapleLineMark.i1[1]";
connectAttr "MaterialMapleLineMark2.o" "MaterialMapleLineMark.i1[2]";
connectAttr "MaterialMapleLineMark3.o" "MaterialMapleLineMark.i1[3]";
connectAttr "MaterialMapleLinePallor.ocr" "MaterialMapleLineMark0.i1";
connectAttr "MaterialMapleLineSkips.ocr" "MaterialMapleLineMark1.i1";
connectAttr "MaterialMapleLineWoodRuns.ocr" "MaterialMapleLineMark2.i1";
connectAttr "MaterialMapleLineBoundaries.o" "MaterialMapleLineMark3.i1";
connectAttr "MaterialMapleLineProud0.o" "MaterialMapleLineProud.i1[0]";
connectAttr "MaterialMapleLineProud1.o" "MaterialMapleLineProud.i1[1]";
connectAttr "MaterialMapleLineProud2.o" "MaterialMapleLineProud.i1[2]";
connectAttr "MaterialMapleLineProud3.o" "MaterialMapleLineProud.i1[3]";
connectAttr "MaterialMapleLineCarpentry.o1" "MaterialMapleLineProud0.i1";
connectAttr "MaterialMapleLineVelour.ocr" "MaterialMapleLineProud1.i1";
connectAttr "MaterialMapleLineFinalTooth.ocr" "MaterialMapleLineProud2.i1";
connectAttr "MaterialMapleLineBoundaries.o" "MaterialMapleLineProud3.i1";
connectAttr "MaterialMapleLineZoneSheen0.o" "MaterialMapleLineZoneSheen.i1[0]";
connectAttr "MaterialMapleLineZoneSheen1.o" "MaterialMapleLineZoneSheen.i1[1]";
connectAttr "MaterialMapleLineZoneSheen2.o" "MaterialMapleLineZoneSheen.i1[2]";
connectAttr "MaterialMapleLineWoodRuns.ocr" "MaterialMapleLineZoneSheen0.i1";
connectAttr "MaterialMapleLineFinalTooth.ocr" "MaterialMapleLineZoneSheen1.i1";
connectAttr "MaterialMapleLinePallor.ocr" "MaterialMapleLineZoneSheen2.i1";
connectAttr "MaterialMapleLineOldBoard0.o" "MaterialMapleLineOldBoard.i1[0]";
connectAttr "MaterialMapleLineCarpentry.o1" "MaterialMapleLineOldBoard0.i1";
connectAttr "MaterialMapleLineFibres0.o" "MaterialMapleLineFibres.i1[0]";
connectAttr "MaterialMapleLineFibres1.o" "MaterialMapleLineFibres.i1[1]";
connectAttr "MaterialMapleLineCarpentry.o1" "MaterialMapleLineFibres0.i1";
connectAttr "MaterialMapleLineFinalTooth.ocr" "MaterialMapleLineFibres1.i1";
connectAttr "MaterialMapleLineStainDifference0.o" "MaterialMapleLineStainDifference.i1[0]"
		;
connectAttr "MaterialMapleLineStainDifference1.o" "MaterialMapleLineStainDifference.i1[1]"
		;
connectAttr "MaterialMapleLineMark.o1" "MaterialMapleLineStainDifference0.i1";
connectAttr "MaterialMapleLineOldBoard.o1" "MaterialMapleLineStainDifference1.i1"
		;
connectAttr "MaterialMapleLineStainDifference.o1" "MaterialMapleLineStainAmount.i1"
		;
connectAttr "MaterialMapleLineDisintegrated.ocr" "MaterialMapleLineStainAmount.i2"
		;
connectAttr "MaterialMapleLineStain0.o" "MaterialMapleLineStain.i1[0]";
connectAttr "MaterialMapleLineStain1.o" "MaterialMapleLineStain.i1[1]";
connectAttr "MaterialMapleLineOldBoard.o1" "MaterialMapleLineStain0.i1";
connectAttr "MaterialMapleLineStainAmount.o" "MaterialMapleLineStain1.i1";
connectAttr "MaterialMapleLineFibrousDamageDifference0.o" "MaterialMapleLineFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialMapleLineFibrousDamageDifference1.o" "MaterialMapleLineFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialMapleLineProud.o1" "MaterialMapleLineFibrousDamageDifference0.i1"
		;
connectAttr "MaterialMapleLineFibres.o1" "MaterialMapleLineFibrousDamageDifference1.i1"
		;
connectAttr "MaterialMapleLineFibrousDamageDifference.o1" "MaterialMapleLineFibrousDamageAmount.i1"
		;
connectAttr "MaterialMapleLineDisintegrated.ocr" "MaterialMapleLineFibrousDamageAmount.i2"
		;
connectAttr "MaterialMapleLineFibrousDamage0.o" "MaterialMapleLineFibrousDamage.i1[0]"
		;
connectAttr "MaterialMapleLineFibrousDamage1.o" "MaterialMapleLineFibrousDamage.i1[1]"
		;
connectAttr "MaterialMapleLineFibres.o1" "MaterialMapleLineFibrousDamage0.i1";
connectAttr "MaterialMapleLineFibrousDamageAmount.o" "MaterialMapleLineFibrousDamage1.i1"
		;
connectAttr "MaterialMapleLineLossOfFinishDifference0.o" "MaterialMapleLineLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialMapleLineLossOfFinishDifference1.o" "MaterialMapleLineLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialMapleLineZoneSheen.o1" "MaterialMapleLineLossOfFinishDifference0.i1"
		;
connectAttr "MaterialMapleLineCarpentry.o1" "MaterialMapleLineLossOfFinishDifference1.i1"
		;
connectAttr "MaterialMapleLineLossOfFinishDifference.o1" "MaterialMapleLineLossOfFinishAmount.i1"
		;
connectAttr "MaterialMapleLineDisintegrated.ocr" "MaterialMapleLineLossOfFinishAmount.i2"
		;
connectAttr "MaterialMapleLineLossOfFinish0.o" "MaterialMapleLineLossOfFinish.i1[0]"
		;
connectAttr "MaterialMapleLineLossOfFinish1.o" "MaterialMapleLineLossOfFinish.i1[1]"
		;
connectAttr "MaterialMapleLineCarpentry.o1" "MaterialMapleLineLossOfFinish0.i1";
connectAttr "MaterialMapleLineLossOfFinishAmount.o" "MaterialMapleLineLossOfFinish1.i1"
		;
connectAttr "MaterialMapleLineStain.o1" "MaterialMapleLineColourInputLimit.ipr";
connectAttr "MaterialMapleLineFibrousDamage.o1" "MaterialMapleLineReliefInputLimit.ipr"
		;
connectAttr "MaterialMapleLineLossOfFinish.o1" "MaterialMapleLineFinishInputLimit.ipr"
		;
connectAttr "MaterialMapleLineColourInputLimit.opr" "MaterialMapleLineBody.v";
connectAttr "MaterialMapleLineFinishInputLimit.opr" "MaterialMapleLineFinish.v";
connectAttr "MaterialMapleLineReliefInputLimit.opr" "MaterialMapleLineFieldSection.v"
		;
connectAttr "MaterialMapleLineBody.oc" "MaterialMapleLine.base_color";
connectAttr "MaterialMapleLineFinish.ocr" "MaterialMapleLine.specular_roughness"
		;
connectAttr "MaterialMapleLineImpression.o" "MaterialMapleLine.n";
connectAttr "MaterialMapleLineBody.oc" "MaterialMapleLine.subsurface_color";
connectAttr "MaterialMapleLineFieldSection.ocr" "MaterialMapleLineImpression.bv"
		;
connectAttr "MaterialMapleLine.out" "MaterialMapleLineCasting.ss";
connectAttr "MaterialMapleLineCouponShape.iog" "MaterialMapleLineCasting.dsm" -na
		;
connectAttr "MaterialMapleLineCasting.msg" "materialInfo8.sg";
connectAttr "polyCube8.out" "polyBevel8.ip";
connectAttr "MaterialMapleLineCouponShape.wm" "polyBevel8.mp";
connectAttr "MaterialMapleLineFieldSection.ocr" "MaterialMapleLineRead.i1x";
connectAttr "MaterialMapleLineFinish.ocr" "MaterialMapleLineRead.i1y";
connectAttr "MaterialSycamoreVeilBreadthFrame.o" "MaterialSycamoreVeilBreadth.uv"
		;
connectAttr "MaterialSycamoreVeilBreadthFrame.ofs" "MaterialSycamoreVeilBreadth.fs"
		;
connectAttr "MaterialSycamoreVeilLengthFrame.o" "MaterialSycamoreVeilLength.uv";
connectAttr "MaterialSycamoreVeilLengthFrame.ofs" "MaterialSycamoreVeilLength.fs"
		;
connectAttr "MaterialSycamoreVeilColourCloudMatrix.o" "MaterialSycamoreVeilColourCloud.uv"
		;
connectAttr "MaterialSycamoreVeilColourCloudMatrix.ofs" "MaterialSycamoreVeilColourCloud.fs"
		;
connectAttr "MaterialSycamoreVeilVelourMatrix.o" "MaterialSycamoreVeilVelour.uv"
		;
connectAttr "MaterialSycamoreVeilVelourMatrix.ofs" "MaterialSycamoreVeilVelour.fs"
		;
connectAttr "MaterialSycamoreVeilFinalToothMatrix.o" "MaterialSycamoreVeilFinalTooth.uv"
		;
connectAttr "MaterialSycamoreVeilFinalToothMatrix.ofs" "MaterialSycamoreVeilFinalTooth.fs"
		;
connectAttr "MaterialSycamoreVeilWoodRunsMatrix.o" "MaterialSycamoreVeilWoodRuns.uv"
		;
connectAttr "MaterialSycamoreVeilWoodRunsMatrix.ofs" "MaterialSycamoreVeilWoodRuns.fs"
		;
connectAttr "MaterialSycamoreVeilSkipsMatrix.o" "MaterialSycamoreVeilSkips.uv";
connectAttr "MaterialSycamoreVeilSkipsMatrix.ofs" "MaterialSycamoreVeilSkips.fs"
		;
connectAttr "MaterialSycamoreVeilKnotRotationMatrix.o" "MaterialSycamoreVeilKnotRotation.uv"
		;
connectAttr "MaterialSycamoreVeilKnotRotationMatrix.ofs" "MaterialSycamoreVeilKnotRotation.fs"
		;
connectAttr "MaterialSycamoreVeilVerticalWander0.o" "MaterialSycamoreVeilVerticalWander.i1[0]"
		;
connectAttr "MaterialSycamoreVeilVerticalWander1.o" "MaterialSycamoreVeilVerticalWander.i1[1]"
		;
connectAttr "MaterialSycamoreVeilVerticalWander2.o" "MaterialSycamoreVeilVerticalWander.i1[2]"
		;
connectAttr "MaterialSycamoreVeilBreadth.ocr" "MaterialSycamoreVeilVerticalWander0.i1"
		;
connectAttr "MaterialSycamoreVeilKnotRotation.ocr" "MaterialSycamoreVeilVerticalWander1.i1"
		;
connectAttr "MaterialSycamoreVeilSkips.ocr" "MaterialSycamoreVeilVerticalWander2.i1"
		;
connectAttr "MaterialSycamoreVeilCrossBreak0.o" "MaterialSycamoreVeilCrossBreak.i1[0]"
		;
connectAttr "MaterialSycamoreVeilCrossBreak1.o" "MaterialSycamoreVeilCrossBreak.i1[1]"
		;
connectAttr "MaterialSycamoreVeilCrossBreak2.o" "MaterialSycamoreVeilCrossBreak.i1[2]"
		;
connectAttr "MaterialSycamoreVeilLength.ocr" "MaterialSycamoreVeilCrossBreak0.i1"
		;
connectAttr "MaterialSycamoreVeilColourCloud.ocr" "MaterialSycamoreVeilCrossBreak1.i1"
		;
connectAttr "MaterialSycamoreVeilWoodRuns.ocr" "MaterialSycamoreVeilCrossBreak2.i1"
		;
connectAttr "MaterialSycamoreVeilVerticalWander.o1" "MaterialSycamoreVeilEarlywoodLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilEarlywoodLimit.opr" "MaterialSycamoreVeilEarlywood.v"
		;
connectAttr "MaterialSycamoreVeilSoftPatchX0.o" "MaterialSycamoreVeilSoftPatchX.i1[0]"
		;
connectAttr "MaterialSycamoreVeilSoftPatchX1.o" "MaterialSycamoreVeilSoftPatchX.i1[1]"
		;
connectAttr "MaterialSycamoreVeilBreadth.ocr" "MaterialSycamoreVeilSoftPatchX0.i1"
		;
connectAttr "MaterialSycamoreVeilLength.ocr" "MaterialSycamoreVeilSoftPatchX1.i1"
		;
connectAttr "MaterialSycamoreVeilSoftPatchY0.o" "MaterialSycamoreVeilSoftPatchY.i1[0]"
		;
connectAttr "MaterialSycamoreVeilSoftPatchY1.o" "MaterialSycamoreVeilSoftPatchY.i1[1]"
		;
connectAttr "MaterialSycamoreVeilBreadth.ocr" "MaterialSycamoreVeilSoftPatchY0.i1"
		;
connectAttr "MaterialSycamoreVeilLength.ocr" "MaterialSycamoreVeilSoftPatchY1.i1"
		;
connectAttr "MaterialSycamoreVeilSoftPatchX.o1" "MaterialSycamoreVeilSoftPatchUU.i1"
		;
connectAttr "MaterialSycamoreVeilSoftPatchX.o1" "MaterialSycamoreVeilSoftPatchUU.i2"
		;
connectAttr "MaterialSycamoreVeilSoftPatchY.o1" "MaterialSycamoreVeilSoftPatchVV.i1"
		;
connectAttr "MaterialSycamoreVeilSoftPatchY.o1" "MaterialSycamoreVeilSoftPatchVV.i2"
		;
connectAttr "MaterialSycamoreVeilSoftPatchRadius0.o" "MaterialSycamoreVeilSoftPatchRadius.i1[0]"
		;
connectAttr "MaterialSycamoreVeilSoftPatchRadius1.o" "MaterialSycamoreVeilSoftPatchRadius.i1[1]"
		;
connectAttr "MaterialSycamoreVeilSoftPatchUU.o" "MaterialSycamoreVeilSoftPatchRadius0.i1"
		;
connectAttr "MaterialSycamoreVeilSoftPatchVV.o" "MaterialSycamoreVeilSoftPatchRadius1.i1"
		;
connectAttr "MaterialSycamoreVeilBoundary0.o" "MaterialSycamoreVeilBoundary.i1[0]"
		;
connectAttr "MaterialSycamoreVeilBoundary1.o" "MaterialSycamoreVeilBoundary.i1[1]"
		;
connectAttr "MaterialSycamoreVeilBoundary2.o" "MaterialSycamoreVeilBoundary.i1[2]"
		;
connectAttr "MaterialSycamoreVeilSoftPatchRadius.o1" "MaterialSycamoreVeilBoundary0.i1"
		;
connectAttr "MaterialSycamoreVeilColourCloud.ocr" "MaterialSycamoreVeilBoundary1.i1"
		;
connectAttr "MaterialSycamoreVeilVelour.ocr" "MaterialSycamoreVeilBoundary2.i1";
connectAttr "MaterialSycamoreVeilBoundary.o1" "MaterialSycamoreVeilDisintegratedLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilDisintegratedLimit.opr" "MaterialSycamoreVeilDisintegrated.v"
		;
connectAttr "MaterialSycamoreVeilCarpentry0.o" "MaterialSycamoreVeilCarpentry.i1[0]"
		;
connectAttr "MaterialSycamoreVeilCarpentry1.o" "MaterialSycamoreVeilCarpentry.i1[1]"
		;
connectAttr "MaterialSycamoreVeilCarpentry2.o" "MaterialSycamoreVeilCarpentry.i1[2]"
		;
connectAttr "MaterialSycamoreVeilCarpentry3.o" "MaterialSycamoreVeilCarpentry.i1[3]"
		;
connectAttr "MaterialSycamoreVeilWoodRuns.ocr" "MaterialSycamoreVeilCarpentry0.i1"
		;
connectAttr "MaterialSycamoreVeilEarlywood.ocr" "MaterialSycamoreVeilCarpentry1.i1"
		;
connectAttr "MaterialSycamoreVeilSkips.ocr" "MaterialSycamoreVeilCarpentry2.i1";
connectAttr "MaterialSycamoreVeilColourCloud.ocr" "MaterialSycamoreVeilCarpentry3.i1"
		;
connectAttr "MaterialSycamoreVeilTideMatrix.o" "MaterialSycamoreVeilTide.uv";
connectAttr "MaterialSycamoreVeilTideMatrix.ofs" "MaterialSycamoreVeilTide.fs";
connectAttr "MaterialSycamoreVeilIsolines0.o" "MaterialSycamoreVeilIsolines.i1[0]"
		;
connectAttr "MaterialSycamoreVeilIsolines1.o" "MaterialSycamoreVeilIsolines.i1[1]"
		;
connectAttr "MaterialSycamoreVeilIsolines2.o" "MaterialSycamoreVeilIsolines.i1[2]"
		;
connectAttr "MaterialSycamoreVeilColourCloud.ocr" "MaterialSycamoreVeilIsolines0.i1"
		;
connectAttr "MaterialSycamoreVeilTide.ocr" "MaterialSycamoreVeilIsolines1.i1";
connectAttr "MaterialSycamoreVeilKnotRotation.ocr" "MaterialSycamoreVeilIsolines2.i1"
		;
connectAttr "MaterialSycamoreVeilIsolines.o1" "MaterialSycamoreVeilBloomALimit.ipr"
		;
connectAttr "MaterialSycamoreVeilBloomALimit.opr" "MaterialSycamoreVeilBloomA.v"
		;
connectAttr "MaterialSycamoreVeilIsolines.o1" "MaterialSycamoreVeilBloomBLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilBloomBLimit.opr" "MaterialSycamoreVeilBloomB.v"
		;
connectAttr "MaterialSycamoreVeilIsolines.o1" "MaterialSycamoreVeilBloomCLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilBloomCLimit.opr" "MaterialSycamoreVeilBloomC.v"
		;
connectAttr "MaterialSycamoreVeilBloomA.ocr" "MaterialSycamoreVeilBoundaries.i[0]"
		;
connectAttr "MaterialSycamoreVeilBloomB.ocr" "MaterialSycamoreVeilBoundaries.i[1]"
		;
connectAttr "MaterialSycamoreVeilBloomC.ocr" "MaterialSycamoreVeilBoundaries.i[2]"
		;
connectAttr "MaterialSycamoreVeilIsolines.o1" "MaterialSycamoreVeilPallorLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilPallorLimit.opr" "MaterialSycamoreVeilPallor.v"
		;
connectAttr "MaterialSycamoreVeilMark0.o" "MaterialSycamoreVeilMark.i1[0]";
connectAttr "MaterialSycamoreVeilMark1.o" "MaterialSycamoreVeilMark.i1[1]";
connectAttr "MaterialSycamoreVeilMark2.o" "MaterialSycamoreVeilMark.i1[2]";
connectAttr "MaterialSycamoreVeilMark3.o" "MaterialSycamoreVeilMark.i1[3]";
connectAttr "MaterialSycamoreVeilPallor.ocr" "MaterialSycamoreVeilMark0.i1";
connectAttr "MaterialSycamoreVeilSkips.ocr" "MaterialSycamoreVeilMark1.i1";
connectAttr "MaterialSycamoreVeilWoodRuns.ocr" "MaterialSycamoreVeilMark2.i1";
connectAttr "MaterialSycamoreVeilBoundaries.o" "MaterialSycamoreVeilMark3.i1";
connectAttr "MaterialSycamoreVeilProud0.o" "MaterialSycamoreVeilProud.i1[0]";
connectAttr "MaterialSycamoreVeilProud1.o" "MaterialSycamoreVeilProud.i1[1]";
connectAttr "MaterialSycamoreVeilProud2.o" "MaterialSycamoreVeilProud.i1[2]";
connectAttr "MaterialSycamoreVeilProud3.o" "MaterialSycamoreVeilProud.i1[3]";
connectAttr "MaterialSycamoreVeilCarpentry.o1" "MaterialSycamoreVeilProud0.i1";
connectAttr "MaterialSycamoreVeilVelour.ocr" "MaterialSycamoreVeilProud1.i1";
connectAttr "MaterialSycamoreVeilFinalTooth.ocr" "MaterialSycamoreVeilProud2.i1"
		;
connectAttr "MaterialSycamoreVeilBoundaries.o" "MaterialSycamoreVeilProud3.i1";
connectAttr "MaterialSycamoreVeilZoneSheen0.o" "MaterialSycamoreVeilZoneSheen.i1[0]"
		;
connectAttr "MaterialSycamoreVeilZoneSheen1.o" "MaterialSycamoreVeilZoneSheen.i1[1]"
		;
connectAttr "MaterialSycamoreVeilZoneSheen2.o" "MaterialSycamoreVeilZoneSheen.i1[2]"
		;
connectAttr "MaterialSycamoreVeilWoodRuns.ocr" "MaterialSycamoreVeilZoneSheen0.i1"
		;
connectAttr "MaterialSycamoreVeilFinalTooth.ocr" "MaterialSycamoreVeilZoneSheen1.i1"
		;
connectAttr "MaterialSycamoreVeilPallor.ocr" "MaterialSycamoreVeilZoneSheen2.i1"
		;
connectAttr "MaterialSycamoreVeilOldBoard0.o" "MaterialSycamoreVeilOldBoard.i1[0]"
		;
connectAttr "MaterialSycamoreVeilCarpentry.o1" "MaterialSycamoreVeilOldBoard0.i1"
		;
connectAttr "MaterialSycamoreVeilFibres0.o" "MaterialSycamoreVeilFibres.i1[0]";
connectAttr "MaterialSycamoreVeilFibres1.o" "MaterialSycamoreVeilFibres.i1[1]";
connectAttr "MaterialSycamoreVeilCarpentry.o1" "MaterialSycamoreVeilFibres0.i1";
connectAttr "MaterialSycamoreVeilFinalTooth.ocr" "MaterialSycamoreVeilFibres1.i1"
		;
connectAttr "MaterialSycamoreVeilStainDifference0.o" "MaterialSycamoreVeilStainDifference.i1[0]"
		;
connectAttr "MaterialSycamoreVeilStainDifference1.o" "MaterialSycamoreVeilStainDifference.i1[1]"
		;
connectAttr "MaterialSycamoreVeilMark.o1" "MaterialSycamoreVeilStainDifference0.i1"
		;
connectAttr "MaterialSycamoreVeilOldBoard.o1" "MaterialSycamoreVeilStainDifference1.i1"
		;
connectAttr "MaterialSycamoreVeilStainDifference.o1" "MaterialSycamoreVeilStainAmount.i1"
		;
connectAttr "MaterialSycamoreVeilDisintegrated.ocr" "MaterialSycamoreVeilStainAmount.i2"
		;
connectAttr "MaterialSycamoreVeilStain0.o" "MaterialSycamoreVeilStain.i1[0]";
connectAttr "MaterialSycamoreVeilStain1.o" "MaterialSycamoreVeilStain.i1[1]";
connectAttr "MaterialSycamoreVeilOldBoard.o1" "MaterialSycamoreVeilStain0.i1";
connectAttr "MaterialSycamoreVeilStainAmount.o" "MaterialSycamoreVeilStain1.i1";
connectAttr "MaterialSycamoreVeilFibrousDamageDifference0.o" "MaterialSycamoreVeilFibrousDamageDifference.i1[0]"
		;
connectAttr "MaterialSycamoreVeilFibrousDamageDifference1.o" "MaterialSycamoreVeilFibrousDamageDifference.i1[1]"
		;
connectAttr "MaterialSycamoreVeilProud.o1" "MaterialSycamoreVeilFibrousDamageDifference0.i1"
		;
connectAttr "MaterialSycamoreVeilFibres.o1" "MaterialSycamoreVeilFibrousDamageDifference1.i1"
		;
connectAttr "MaterialSycamoreVeilFibrousDamageDifference.o1" "MaterialSycamoreVeilFibrousDamageAmount.i1"
		;
connectAttr "MaterialSycamoreVeilDisintegrated.ocr" "MaterialSycamoreVeilFibrousDamageAmount.i2"
		;
connectAttr "MaterialSycamoreVeilFibrousDamage0.o" "MaterialSycamoreVeilFibrousDamage.i1[0]"
		;
connectAttr "MaterialSycamoreVeilFibrousDamage1.o" "MaterialSycamoreVeilFibrousDamage.i1[1]"
		;
connectAttr "MaterialSycamoreVeilFibres.o1" "MaterialSycamoreVeilFibrousDamage0.i1"
		;
connectAttr "MaterialSycamoreVeilFibrousDamageAmount.o" "MaterialSycamoreVeilFibrousDamage1.i1"
		;
connectAttr "MaterialSycamoreVeilLossOfFinishDifference0.o" "MaterialSycamoreVeilLossOfFinishDifference.i1[0]"
		;
connectAttr "MaterialSycamoreVeilLossOfFinishDifference1.o" "MaterialSycamoreVeilLossOfFinishDifference.i1[1]"
		;
connectAttr "MaterialSycamoreVeilZoneSheen.o1" "MaterialSycamoreVeilLossOfFinishDifference0.i1"
		;
connectAttr "MaterialSycamoreVeilCarpentry.o1" "MaterialSycamoreVeilLossOfFinishDifference1.i1"
		;
connectAttr "MaterialSycamoreVeilLossOfFinishDifference.o1" "MaterialSycamoreVeilLossOfFinishAmount.i1"
		;
connectAttr "MaterialSycamoreVeilDisintegrated.ocr" "MaterialSycamoreVeilLossOfFinishAmount.i2"
		;
connectAttr "MaterialSycamoreVeilLossOfFinish0.o" "MaterialSycamoreVeilLossOfFinish.i1[0]"
		;
connectAttr "MaterialSycamoreVeilLossOfFinish1.o" "MaterialSycamoreVeilLossOfFinish.i1[1]"
		;
connectAttr "MaterialSycamoreVeilCarpentry.o1" "MaterialSycamoreVeilLossOfFinish0.i1"
		;
connectAttr "MaterialSycamoreVeilLossOfFinishAmount.o" "MaterialSycamoreVeilLossOfFinish1.i1"
		;
connectAttr "MaterialSycamoreVeilStain.o1" "MaterialSycamoreVeilColourInputLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilFibrousDamage.o1" "MaterialSycamoreVeilReliefInputLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilLossOfFinish.o1" "MaterialSycamoreVeilFinishInputLimit.ipr"
		;
connectAttr "MaterialSycamoreVeilColourInputLimit.opr" "MaterialSycamoreVeilBody.v"
		;
connectAttr "MaterialSycamoreVeilFinishInputLimit.opr" "MaterialSycamoreVeilFinish.v"
		;
connectAttr "MaterialSycamoreVeilReliefInputLimit.opr" "MaterialSycamoreVeilFieldSection.v"
		;
connectAttr "MaterialSycamoreVeilBody.oc" "MaterialSycamoreVeil.base_color";
connectAttr "MaterialSycamoreVeilFinish.ocr" "MaterialSycamoreVeil.specular_roughness"
		;
connectAttr "MaterialSycamoreVeilImpression.o" "MaterialSycamoreVeil.n";
connectAttr "MaterialSycamoreVeilBody.oc" "MaterialSycamoreVeil.subsurface_color"
		;
connectAttr "MaterialSycamoreVeilFieldSection.ocr" "MaterialSycamoreVeilImpression.bv"
		;
connectAttr "MaterialSycamoreVeil.out" "MaterialSycamoreVeilCasting.ss";
connectAttr "MaterialSycamoreVeilCouponShape.iog" "MaterialSycamoreVeilCasting.dsm"
		 -na;
connectAttr "MaterialSycamoreVeilCasting.msg" "materialInfo9.sg";
connectAttr "polyCube9.out" "polyBevel9.ip";
connectAttr "MaterialSycamoreVeilCouponShape.wm" "polyBevel9.mp";
connectAttr "MaterialSycamoreVeilFieldSection.ocr" "MaterialSycamoreVeilRead.i1x"
		;
connectAttr "MaterialSycamoreVeilFinish.ocr" "MaterialSycamoreVeilRead.i1y";
connectAttr "MaterialSillCubesCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialLedgerFaultCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCellarRiserCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialCaskFootCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBleachedJoistCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialPaleBeechCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialBastRagCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialMapleLineCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSycamoreVeilCasting.pa" ":renderPartition.st" -na;
connectAttr "MaterialSillCubes.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialLedgerFault.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCellarRiser.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialCaskFoot.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBleachedJoist.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialPaleBeech.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialBastRag.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialMapleLine.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSycamoreVeil.msg" ":defaultShaderList1.s" -na;
connectAttr "MaterialSillCubesBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesSkipsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesCrossBreak.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesCrossBreak0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesCrossBreak1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesCrossBreak2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchX0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchX1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchY0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchY1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchUU.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchVV.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesBoundary.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesBoundary0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesBoundary1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesBoundary2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesCarpentry.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesCarpentry0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesCarpentry1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesCarpentry2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesCarpentry3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesLongFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesShortFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesArrestedLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSillCubesBrittle.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesBrittleLines.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesLipsLimit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesCore.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesCore0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesCore1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesCore2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesCore3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesUnseated.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesUnseated0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesUnseated1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesUnseated2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesUnseated3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesPoles.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesPoles0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesPoles1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesPoles2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesOldBoard.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesOldBoard0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesStainAmount.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSillCubesFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesFibrousDamage.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSillCubesFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesLossOfFinish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesLossOfFinish0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSillCubesLossOfFinish1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSillCubesColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSillCubesImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSillCubesRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultSkipsMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultCrossBreak.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultCrossBreak0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultCrossBreak1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultCrossBreak2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultSoftPatchX0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultSoftPatchX1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultSoftPatchY0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultSoftPatchY1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultSoftPatchUU.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultSoftPatchVV.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultBoundary.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultBoundary0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultBoundary1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultBoundary2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultCarpentry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultCarpentry0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultCarpentry1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultCarpentry2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultCarpentry3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultLongFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultShortFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultArrestedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultBrittle.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultBrittleLines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLipsLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultCore.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultCore0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultCore1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultCore2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultCore3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultUnseated.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultUnseated0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultUnseated1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultUnseated2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultUnseated3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultPoles.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultPoles0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultPoles1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultPoles2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultOldBoard.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultOldBoard0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultStainAmount.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialLedgerFaultStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialLedgerFaultFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFibrousDamage.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinish.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinish0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultLossOfFinish1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialLedgerFaultImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialLedgerFaultRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLengthFrame.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserSkipsMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserCrossBreak.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserCrossBreak0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserCrossBreak1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserCrossBreak2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserSoftPatchX0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserSoftPatchX1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserSoftPatchY0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserSoftPatchY1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserSoftPatchUU.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserSoftPatchVV.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserBoundary.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserBoundary0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserBoundary1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserBoundary2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserCarpentry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserCarpentry0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserCarpentry1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserCarpentry2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserCarpentry3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserLongFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserShortFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserArrestedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserBrittle.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserBrittleLines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLipsLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserCore.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserCore0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserCore1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserCore2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserCore3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserUnseated.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserUnseated0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserUnseated1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserUnseated2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserUnseated3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserPoles.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserPoles0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserPoles1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserPoles2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserOldBoard.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserOldBoard0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserStainAmount.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCellarRiserStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCellarRiserFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFibrousDamage.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinish.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinish0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserLossOfFinish1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCellarRiserImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCellarRiserRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCaskFootSkipsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootVerticalWander.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCaskFootVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootCrossBreak.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCrossBreak0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootCrossBreak1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootCrossBreak2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootEarlywoodLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCaskFootSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootSoftPatchX0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootSoftPatchX1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootSoftPatchY0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootSoftPatchY1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootSoftPatchUU.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootSoftPatchVV.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootBoundary.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootBoundary0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootBoundary1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootBoundary2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootCarpentry.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCarpentry0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCarpentry1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCarpentry2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCarpentry3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootLongFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootShortFractureLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootArrestedLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootBrittle.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootBrittleLines.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootLipsLimit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCore.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCore0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCore1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCore2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootCore3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootUnseated.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootUnseated0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootUnseated1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootUnseated2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootUnseated3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootPoles.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootPoles0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootPoles1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootPoles2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootOldBoard.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootOldBoard0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootStainAmount.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootFibrousDamage.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootFibrousDamage0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCaskFootFibrousDamage1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialCaskFootLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootLossOfFinish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootLossOfFinish0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootLossOfFinish1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialCaskFootColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialCaskFootImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialCaskFootRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSkipsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCrossBreak.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCrossBreak0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCrossBreak1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCrossBreak2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchX.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchY.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistBoundary.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistBoundary0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBleachedJoistBoundary1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBleachedJoistBoundary2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBleachedJoistDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCarpentry.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBleachedJoistCarpentry0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCarpentry1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCarpentry2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistCarpentry3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLongBundlesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistPithLimit.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBleachedJoistPale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistPale0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistPale1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistPale2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistPale3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistRaised.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistRaised0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistRaised1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistRaised2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistRaised3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistMatting.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistMatting0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistMatting1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistMatting2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistOldBoard.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistOldBoard0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBleachedJoistFibres.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistFibres0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistFibres1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistStainAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBleachedJoistStain0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistStain1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBleachedJoistFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFibrousDamage.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinish.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinish0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistLossOfFinish1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBleachedJoistRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechSkipsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechCrossBreak.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechCrossBreak0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechCrossBreak1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechCrossBreak2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchX0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchX1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchY0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchY1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchUU.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchVV.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechBoundary.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechBoundary0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechBoundary1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechBoundary2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechCarpentry.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechCarpentry0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechCarpentry1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechCarpentry2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechCarpentry3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechLongBundlesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechPithLimit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechPale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechPale0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechPale1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechPale2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechPale3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechRaised.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechRaised0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechRaised1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechRaised2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechRaised3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechMatting.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechMatting0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechMatting1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechMatting2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechOldBoard.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechOldBoard0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechStainAmount.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialPaleBeechFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechFibrousDamage.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPaleBeechFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechLossOfFinish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechLossOfFinish0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPaleBeechLossOfFinish1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialPaleBeechColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialPaleBeechImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialPaleBeechRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagLengthFrame.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagSkipsMatrix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagVerticalWander.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagVerticalWander0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBastRagVerticalWander1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBastRagVerticalWander2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBastRagCrossBreak.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCrossBreak0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCrossBreak1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCrossBreak2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagEarlywoodLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchX0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchX1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchY0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchY1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchUU.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchVV.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagSoftPatchRadius.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBastRagSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagBoundary.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagBoundary0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagBoundary1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagBoundary2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagCarpentry.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCarpentry0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCarpentry1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCarpentry2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagCarpentry3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagLongBundlesMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagPithLimit.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagPale.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagPale0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagPale1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagPale2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagPale3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagRaised.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagRaised0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagRaised1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagRaised2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagRaised3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagMatting.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagMatting0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagMatting1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagMatting2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagOldBoard.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagOldBoard0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagStainDifference.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialBastRagStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagStainAmount.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagFibrousDamage.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagFibrousDamage0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagFibrousDamage1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagLossOfFinish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagLossOfFinish0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagLossOfFinish1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialBastRagColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialBastRagImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialBastRagRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineBreadthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineLengthFrame.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineVelourMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineSkipsMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineCrossBreak.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineCrossBreak0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineCrossBreak1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineCrossBreak2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineSoftPatchX.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchX0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchX1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchY.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchY0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchY1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchUU.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchVV.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineBoundary.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineBoundary0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineBoundary1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineBoundary2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineCarpentry.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineCarpentry0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineCarpentry1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineCarpentry2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineCarpentry3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineTideMatrix.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineIsolines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineIsolines0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineIsolines1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineIsolines2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineBloomALimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineBloomBLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineBloomCLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineBoundaries.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLinePallorLimit.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineMark.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineMark0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineMark1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineMark2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineMark3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineProud.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineProud0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineProud1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineProud2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineProud3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineZoneSheen.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineZoneSheen0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineZoneSheen1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineZoneSheen2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineOldBoard.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineOldBoard0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineFibres0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineFibres1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineStainAmount.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialMapleLineFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineFibrousDamage.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialMapleLineFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineLossOfFinish.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineLossOfFinish0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialMapleLineLossOfFinish1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialMapleLineColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialMapleLineImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialMapleLineRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilBreadthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLengthFrame.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilColourCloudMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilVelourMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFinalToothMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilWoodRunsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSkipsMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilKnotRotationMatrix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilVerticalWander.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilVerticalWander0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilVerticalWander1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilVerticalWander2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilCrossBreak.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilCrossBreak0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilCrossBreak1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilCrossBreak2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilEarlywoodLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchX.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilSoftPatchX0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchX1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchY.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilSoftPatchY0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchY1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchUU.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchVV.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchRadius.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchRadius0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilSoftPatchRadius1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilBoundary.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilBoundary0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilBoundary1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilBoundary2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilDisintegratedLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilCarpentry.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilCarpentry0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilCarpentry1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilCarpentry2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilCarpentry3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilTideMatrix.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilIsolines.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilIsolines0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilIsolines1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilIsolines2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilBloomALimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilBloomBLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilBloomCLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilBoundaries.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilPallorLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilMark.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilMark0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilMark1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilMark2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilMark3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilProud.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilProud0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilProud1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilProud2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilProud3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilZoneSheen.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilZoneSheen0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilZoneSheen1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilZoneSheen2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilOldBoard.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilOldBoard0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilFibres.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilFibres0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilFibres1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "MaterialSycamoreVeilStainDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilStainDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilStainDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilStainAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilStain.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilStain0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilStain1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "MaterialSycamoreVeilFibrousDamageDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFibrousDamageDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFibrousDamageDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFibrousDamageAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFibrousDamage.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFibrousDamage0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFibrousDamage1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinishDifference.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinishDifference0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinishDifference1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinishAmount.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinish.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinish0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilLossOfFinish1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilColourInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilReliefInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilFinishInputLimit.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "MaterialSycamoreVeilImpression.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "MaterialSycamoreVeilRead.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "MaterialSillCubesBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesDisintegrated.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesLongFracture.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesShortFracture.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesArrested.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesLips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSillCubesFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultDisintegrated.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialLedgerFaultLongFracture.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultShortFracture.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialLedgerFaultArrested.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultLips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialLedgerFaultFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserDisintegrated.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCellarRiserLongFracture.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserShortFracture.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialCellarRiserArrested.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserLips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCellarRiserFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootDisintegrated.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootLongFracture.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootShortFracture.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootArrested.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootLips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialCaskFootFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistColourCloud.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBleachedJoistVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistKnotRotation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBleachedJoistEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistDisintegrated.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBleachedJoistLongBundles.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialBleachedJoistPith.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBleachedJoistFieldSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialPaleBeechBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechDisintegrated.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechLongBundles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechPith.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialPaleBeechFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagDisintegrated.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagLongBundles.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagPith.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialBastRagFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineKnotRotation.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineDisintegrated.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineTide.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineBloomA.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineBloomB.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineBloomC.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLinePallor.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialMapleLineFieldSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilBreadth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilLength.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilColourCloud.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilVelour.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilFinalTooth.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilWoodRuns.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilSkips.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilKnotRotation.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSycamoreVeilEarlywood.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilDisintegrated.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "MaterialSycamoreVeilTide.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilBloomA.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilBloomB.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilBloomC.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilPallor.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilBody.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilFinish.msg" ":defaultTextureList1.tx" -na;
connectAttr "MaterialSycamoreVeilFieldSection.msg" ":defaultTextureList1.tx" -na
		;
// End of TimberLoss.ma
