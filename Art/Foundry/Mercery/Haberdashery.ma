//Maya ASCII 2027ff03 scene
//Name: Haberdashery.ma
//Last modified: Tue, Dec 15, 2026 06:02:13 PM
//Codeset: UTF-8
requires maya "2027ff03";
requires -nodeType "aiStandardSurface" "mtoa" "5.6.4";
currentUnit -l centimeter -a degree -t film;
fileInfo "application" "maya";
fileInfo "product" "Maya 2027";
fileInfo "version" "2027";
fileInfo "cutIdentifier" "202611131425-e0ccee1081";
fileInfo "osv" "Mac OS X 20.4.1";
fileInfo "UUID" "4D1E2F30-8941-CB5B-78F5-3F9BC2982028";
createNode transform -s -n "persp";
	rename -uid "8954CCEA-FD42-9B8E-94AD-FA9C6727A9AF";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 28 21 28 ;
	setAttr ".r" -type "double3" -27.938352729602379 44.999999999999972 -5.172681101354183e-14 ;
createNode camera -s -n "perspShape" -p "persp";
	rename -uid "6CF0F279-E64A-B25F-7361-5EBAA41B919E";
	setAttr -k off ".v" no;
	setAttr ".fl" 34.999999999999993;
	setAttr ".coi" 44.82186966202994;
	setAttr ".imn" -type "string" "persp";
	setAttr ".den" -type "string" "persp_depth";
	setAttr ".man" -type "string" "persp_mask";
	setAttr ".hc" -type "string" "viewSet -p %camera";
createNode transform -s -n "top";
	rename -uid "99ED49BD-4A48-BC9C-5896-39B84DCA9B33";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 1000.1 0 ;
	setAttr ".r" -type "double3" -89.999999999999986 0 0 ;
createNode camera -s -n "topShape" -p "top";
	rename -uid "0FC78385-9048-7786-D816-948390CBE01B";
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
	rename -uid "C601F32F-9744-FABC-6614-F9A0F21E2274";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 0 0 1000.1 ;
createNode camera -s -n "frontShape" -p "front";
	rename -uid "039B72CC-6647-3E30-E077-59B3D872DCFB";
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
	rename -uid "069E05AE-6D4A-D359-AC6F-62AC6D8DA2A8";
	setAttr ".v" no;
	setAttr ".t" -type "double3" 1000.1 0 0 ;
	setAttr ".r" -type "double3" 0 89.999999999999986 0 ;
createNode camera -s -n "sideShape" -p "side";
	rename -uid "6A91D3DB-B54B-7879-6679-A8AB891C4816";
	setAttr -k off ".v" no;
	setAttr ".rnd" no;
	setAttr ".coi" 1000.1;
	setAttr ".ow" 30;
	setAttr ".imn" -type "string" "side";
	setAttr ".den" -type "string" "side_depth";
	setAttr ".man" -type "string" "side_mask";
	setAttr ".hc" -type "string" "viewSet -s %camera";
	setAttr ".o" yes;
createNode transform -n "StockFlockWallpaperBench";
	rename -uid "5D5AF5F6-EF48-63D3-3243-0DB760F73D91";
createNode mesh -n "StockFlockWallpaperBenchShape" -p "StockFlockWallpaperBench";
	rename -uid "196DF02F-8545-69CF-8396-C9BC72484B8F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPrintedWallpaperBench";
	rename -uid "8B3A0609-9541-59D9-EF30-E68F8B9F41D3";
	setAttr ".t" -type "double3" 48 0 0 ;
createNode mesh -n "StockPrintedWallpaperBenchShape" -p "StockPrintedWallpaperBench";
	rename -uid "0CB32250-9E46-7A67-2F35-DF99A22B29DE";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockEmbossedPaperBench";
	rename -uid "3BD961F2-BA41-148D-A20F-B884A45A2914";
	setAttr ".t" -type "double3" 96 0 0 ;
createNode mesh -n "StockEmbossedPaperBenchShape" -p "StockEmbossedPaperBench";
	rename -uid "5949AEF6-6540-B343-2F59-BCB34454D140";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockLincrustaBench";
	rename -uid "7D0C4193-A74E-1C6D-B486-78ADB2CE64A2";
	setAttr ".t" -type "double3" 144 0 0 ;
createNode mesh -n "StockLincrustaBenchShape" -p "StockLincrustaBench";
	rename -uid "9C3FC910-FA44-0892-E01A-99A2924F5F2A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPaintedFloorclothBench";
	rename -uid "712EF7F8-E44D-45B1-31A3-D598761C2E14";
	setAttr ".t" -type "double3" 192 0 0 ;
createNode mesh -n "StockPaintedFloorclothBenchShape" -p "StockPaintedFloorclothBench";
	rename -uid "D8E42BD4-4C4A-EE8D-55EE-94B849D5900A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockKamptuliconBench";
	rename -uid "033554B6-E74B-874B-3601-87B419121AD5";
	setAttr ".t" -type "double3" 240 0 0 ;
createNode mesh -n "StockKamptuliconBenchShape" -p "StockKamptuliconBench";
	rename -uid "9DA7D3BC-3444-4DAF-54C4-2C9FA245BD6B";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockLinoleumBench";
	rename -uid "73882341-A64E-A37B-5E4A-0D9D9C37AF9D";
	setAttr ".t" -type "double3" 0 0 48 ;
createNode mesh -n "StockLinoleumBenchShape" -p "StockLinoleumBench";
	rename -uid "5092C9B2-8A4C-1E18-C6EB-AEAF0EB86D1F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockPulpReliefCeilingPaperBench";
	rename -uid "033CE632-CB41-D406-6BAB-AEBCD2E2B0C1";
	setAttr ".t" -type "double3" 48 0 48 ;
createNode mesh -n "StockPulpReliefCeilingPaperBenchShape" -p "StockPulpReliefCeilingPaperBench";
	rename -uid "9C3F8F2B-D040-F8AC-87DF-A9BDF07DEF42";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockImitationGiltLeatherHangingBench";
	rename -uid "85355898-3245-8F95-6ABB-5CB8E01FBA3E";
	setAttr ".t" -type "double3" 96 0 48 ;
createNode mesh -n "StockImitationGiltLeatherHangingBenchShape" -p "StockImitationGiltLeatherHangingBench";
	rename -uid "E292DBE7-EF46-337C-1957-4EB4D848FBE1";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockWoodgrainPaperHangingBench";
	rename -uid "747AB26D-4F45-FA26-04F6-ADA633A892BA";
	setAttr ".t" -type "double3" 144 0 48 ;
createNode mesh -n "StockWoodgrainPaperHangingBenchShape" -p "StockWoodgrainPaperHangingBench";
	rename -uid "894516DD-B849-630C-0D98-DFB44306892A";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockInlaidCorkFloorCoveringBench";
	rename -uid "75B579A5-8840-3089-8F21-81A23B83667E";
	setAttr ".t" -type "double3" 192 0 48 ;
createNode mesh -n "StockInlaidCorkFloorCoveringBenchShape" -p "StockInlaidCorkFloorCoveringBench";
	rename -uid "7156B818-C640-727D-CABD-2F83B2AABF5C";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockEmbossedBookbindersClothBench";
	rename -uid "1919BE4D-1E46-60F0-C466-28A50766BC90";
	setAttr ".t" -type "double3" 240 0 48 ;
createNode mesh -n "StockEmbossedBookbindersClothBenchShape" -p "StockEmbossedBookbindersClothBench";
	rename -uid "873E6E64-6747-F2DB-9ED1-A580116F94CF";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockNeedlepointCanvasBench";
	rename -uid "02A0219E-1747-6CCC-37E8-788069D3AB9F";
	setAttr ".t" -type "double3" 0 0 96 ;
createNode mesh -n "StockNeedlepointCanvasBenchShape" -p "StockNeedlepointCanvasBench";
	rename -uid "DD70CDD1-104D-70EC-19F6-A5BE6AB79485";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockBerlinWoolWorkBench";
	rename -uid "D7846F84-144F-5432-98F7-F6A8ACE52291";
	setAttr ".t" -type "double3" 48 0 96 ;
createNode mesh -n "StockBerlinWoolWorkBenchShape" -p "StockBerlinWoolWorkBench";
	rename -uid "A85920B6-7549-1DCC-133C-D7B2941B595F";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockGuipureInsertionBench";
	rename -uid "0F360212-334D-1351-B518-248DC15F2B4F";
	setAttr ".t" -type "double3" 96 0 96 ;
createNode mesh -n "StockGuipureInsertionBenchShape" -p "StockGuipureInsertionBench";
	rename -uid "2065795A-E24F-80EC-0D8C-20ABD1CC8E34";
	setAttr -k off ".v";
	setAttr ".vir" yes;
	setAttr ".vif" yes;
	setAttr ".uvst[0].uvsn" -type "string" "map1";
	setAttr ".cuvs" -type "string" "map1";
	setAttr ".dcc" -type "string" "Diffuse";
	setAttr ".covm[0]"  0 1 1;
	setAttr ".cdvm[0]"  0 1 1;
	setAttr ".ndt" 0;
createNode transform -n "StockElasticBootGussetBench";
	rename -uid "6A506716-DA48-B925-3E5E-348ECEB4B130";
	setAttr ".t" -type "double3" 144 0 96 ;
createNode mesh -n "StockElasticBootGussetBenchShape" -p "StockElasticBootGussetBench";
	rename -uid "024FB5C0-2646-A507-8794-8AAA18CEABFB";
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
	rename -uid "64A2927E-C941-73F6-56C6-6EA21A96C085";
	setAttr -s 18 ".lnk";
	setAttr -s 18 ".slnk";
createNode shapeEditorManager -n "shapeEditorManager";
	rename -uid "8D3E013E-ED42-570B-482B-F19978784C20";
createNode poseInterpolatorManager -n "poseInterpolatorManager";
	rename -uid "2ABCC9B6-8843-021E-9C6C-438FAB9AE8E2";
createNode displayLayerManager -n "layerManager";
	rename -uid "197D60A0-9041-15AC-79C6-B0B170FFB548";
createNode displayLayer -n "defaultLayer";
	rename -uid "320C71D9-0248-7F70-CC3C-6294AE74827B";
	setAttr ".ufem" -type "stringArray" 0  ;
createNode renderLayerManager -n "renderLayerManager";
	rename -uid "6DD7DA5C-9049-D490-88AA-37ADC30970C0";
createNode renderLayer -n "defaultRenderLayer";
	rename -uid "D84BEB31-1F4E-B234-2372-67A464CA0997";
	setAttr ".g" yes;
createNode fractal -n "StockFlockWallpaperFormation";
	rename -uid "BD110063-CD45-579C-C6A9-AC8C4BF65A66";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockFlockWallpaperFormationChart";
	rename -uid "FEFFB3EC-714D-492C-778E-75B8C8FE208E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 4.6921463 3.1639349 ;
createNode fractal -n "StockFlockWallpaperStriation";
	rename -uid "593F72A5-2A4F-FCBF-02CA-3CBCECA4D3C1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockFlockWallpaperStriationChart";
	rename -uid "0578AD7A-064D-5DC0-83F6-31814A2602E3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 5.1387873 3.465107 ;
createNode fractal -n "StockFlockWallpaperFibreTips";
	rename -uid "56B5C4D5-4147-F582-CF53-139F82BC3B46";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockFlockWallpaperFibreTipsChart";
	rename -uid "8FAFC6B6-DD49-E42C-5CAF-FB9013DF8AF3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 224 ;
	setAttr ".of" -type "float2" 5.5854282 3.766279 ;
createNode place2dTexture -n "StockFlockWallpaperGuardHairSpacing";
	rename -uid "8131C647-2B4C-47CD-307A-7ABD49D5365C";
	setAttr ".re" -type "float2" 318 1 ;
createNode ramp -n "StockFlockWallpaperGuardHair";
	rename -uid "7F4ACAE5-2E41-50D1-0A33-4D8DB2F25CAF";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode fractal -n "StockFlockWallpaperUndercoat";
	rename -uid "F83979B3-6F41-72B4-D38B-5D9F5DC62CCF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockFlockWallpaperUndercoatChart";
	rename -uid "C1C1810C-4E48-3A0F-85A9-58A637E88C47";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 228 362 ;
	setAttr ".of" -type "float2" 6.0320692 4.067451 ;
createNode plusMinusAverage -n "StockFlockWallpaperPoints";
	rename -uid "13338472-DD4A-2568-A8C1-F780166AAF26";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFlockWallpaperPoints0";
	rename -uid "F51C8BF1-0E43-502F-9DD8-0486D4EE92E2";
	setAttr ".i2" 0.57;
createNode multDL -n "StockFlockWallpaperPoints1";
	rename -uid "DCEEE7E3-6B41-7687-2943-54801D03F8FE";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockFlockWallpaperCombDirection";
	rename -uid "ED3A1A23-FA40-B6A0-C6EA-6FA60CA98678";
createNode place2dTexture -n "StockFlockWallpaperOutlineSpacing";
	rename -uid "82BF6584-6C4C-419A-C38E-0CADFA06EEF4";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockFlockWallpaperOutline";
	rename -uid "6C969EC3-FD42-C32E-FD65-D2B5F7699CAA";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockFlockWallpaperButtonSpacing";
	rename -uid "26666351-F244-70BD-8EA5-86A0200069BB";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockFlockWallpaperButton";
	rename -uid "AD4DFD32-A744-BD1D-6CE4-ABB287108EF4";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockFlockWallpaperPetalSpacing";
	rename -uid "E2144F09-A844-7059-49A8-639627D8A4DF";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.19599999 0 ;
createNode ramp -n "StockFlockWallpaperPetal";
	rename -uid "6F3C3423-594F-002A-DB9B-76A0821E2ED8";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockFlockWallpaperBudSpacing";
	rename -uid "2677EA43-E047-0EB4-17B8-1F9A346D4AC7";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.19599999 0 ;
createNode ramp -n "StockFlockWallpaperBud";
	rename -uid "D6F4A3B7-5149-F73A-AC21-42B2ED5F769D";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockFlockWallpaperLeaves";
	rename -uid "E468AB18-5742-DAE6-860B-B39090A9823D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFlockWallpaperLeaves0";
	rename -uid "6BDE93FE-F842-F262-4AFA-C1839BDCBA8F";
	setAttr ".i2" 0.5;
createNode multDL -n "StockFlockWallpaperLeaves1";
	rename -uid "FB00B644-4344-C7ED-E981-879DCFB6B134";
	setAttr ".i2" 0.5;
createNode place2dTexture -n "StockFlockWallpaperReedSpacing";
	rename -uid "BF1E70E8-7E46-AE33-EC08-1DAE45CB0622";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockFlockWallpaperReed";
	rename -uid "D6E374FB-B54D-43B6-E5F0-FD9E72E8B878";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode plusMinusAverage -n "StockFlockWallpaperSizeBlock";
	rename -uid "9F833146-0B4A-4AA8-EE19-0BBBA8FD0BAF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperSizeBlock0";
	rename -uid "09DD08A8-3E42-A21E-4FBC-9490BB3993C2";
	setAttr ".i2" 0.37;
createNode multDL -n "StockFlockWallpaperSizeBlock1";
	rename -uid "746E64A3-FC4E-C679-56D2-1DAD317EF3A3";
	setAttr ".i2" 0.15;
createNode multDL -n "StockFlockWallpaperSizeBlock2";
	rename -uid "65C5D117-3E4D-6114-C94B-4D8276EFBABA";
	setAttr ".i2" 0.35;
createNode multDL -n "StockFlockWallpaperSizeBlock3";
	rename -uid "D0E3EC7F-954F-EB81-000F-0AB271087437";
	setAttr ".i2" 0.13;
createNode ramp -n "StockFlockWallpaperGlueBed";
	rename -uid "378E74FE-6A4C-E6BE-FDE1-F99455CC85C9";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.15000000596046448;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.36500000953674316;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.55000001192092896;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode plusMinusAverage -n "StockFlockWallpaperCutNap";
	rename -uid "045AF05D-7E45-4BE0-0A11-C187E91446A3";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockFlockWallpaperCutNap0";
	rename -uid "9F729864-8242-E98B-113F-BBB65153BE5A";
	setAttr ".i2" 0.72;
createNode multDL -n "StockFlockWallpaperCutNap1";
	rename -uid "1399AC94-DB4F-E84A-5593-44A05EDD87B3";
	setAttr ".i2" 0.28;
createNode blendColors -n "StockFlockWallpaperWoolTips";
	rename -uid "712D1008-DF4C-5CF3-4B38-B8878B6F8E7E";
createNode plusMinusAverage -n "StockFlockWallpaperImpression";
	rename -uid "4A4F02D0-6546-269E-7A59-DF8F3ACE5C0F";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperImpression0";
	rename -uid "21CA8468-7D40-73AF-B8F2-F8BCC5B637FE";
	setAttr ".i2" 0.7;
createNode multDL -n "StockFlockWallpaperImpression1";
	rename -uid "17BABA2F-614D-5C79-3548-C6AD3812BB8A";
	setAttr ".i2" 0.14;
createNode multDL -n "StockFlockWallpaperImpression2";
	rename -uid "F0C5FD9B-0742-F6CC-13E1-5FB683BA0C7E";
	setAttr ".i2" 0.1;
createNode multDL -n "StockFlockWallpaperImpression3";
	rename -uid "D57DDB34-5542-47BD-7AE7-ECA6D398E98B";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockFlockWallpaperContact";
	rename -uid "302FE57C-654E-DD29-3B2E-B197746369F8";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperContact0";
	rename -uid "44B7E098-6446-5F1C-7C19-0F831D959A70";
	setAttr ".i2" 0.66;
createNode multDL -n "StockFlockWallpaperContact1";
	rename -uid "F8CF7BEF-BE46-059C-B2E2-7D90DE13E1F4";
	setAttr ".i2" 0.14;
createNode multDL -n "StockFlockWallpaperContact2";
	rename -uid "BB6AB2A2-FD4E-266A-D793-2BB801800755";
	setAttr ".i2" 0.17;
createNode multDL -n "StockFlockWallpaperContact3";
	rename -uid "EA24E1BD-204D-1445-8A57-29863ED54CAB";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockFlockWallpaperSizing";
	rename -uid "65209C97-A146-712A-4C4B-C69645811351";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockFlockWallpaperSizing0";
	rename -uid "346FA23D-A34A-A7EE-144C-5C85EFA61DCE";
	setAttr ".i2" 0.56;
createNode multDL -n "StockFlockWallpaperSizing1";
	rename -uid "E9E27000-D440-C468-E9C6-519A30B428D8";
	setAttr ".i2" 0.23;
createNode multDL -n "StockFlockWallpaperSizing2";
	rename -uid "BD8F8561-2742-B0E2-2989-B4AE5C742C1F";
	setAttr ".i2" 0.13;
createNode multDL -n "StockFlockWallpaperSizing3";
	rename -uid "12D02E15-CE48-FBE6-96E1-70BCA536233B";
	setAttr ".i2" 0.08;
createNode ramp -n "StockFlockWallpaperPigment";
	rename -uid "7A0E541A-534B-799C-7E86-7493D40D9108";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.0080231931 0.0069954102 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.099898726 0.035601314 0.019382361 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.29613826 0.056128491 0.035601314 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.47353148 0.13013647 0.063010015 ;
createNode ramp -n "StockFlockWallpaperScatter";
	rename -uid "8537F48A-9549-C1E4-5A2D-E0826F11E90B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.85500002 0.85500002 0.85500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
createNode ramp -n "StockFlockWallpaperSection";
	rename -uid "AF034B5A-2244-BFA2-8D5C-EA9780BC671A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockFlockWallpaperStrike";
	rename -uid "27BD44A5-2442-8AEE-7335-74B3BBA826B0";
	setAttr ".bd" 0.092000000178813934;
createNode aiStandardSurface -n "StockFlockWallpaper";
	rename -uid "47DF612E-5E43-5F46-871A-B1871E924E70";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 21 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 28 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.81999999284744263;
	setAttr ".sheen_roughness" 0.86100000143051147;
	setAttr ".thin_walled" yes;
	setAttr ".coat_roughness" 0.74000000953674316;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"ground paper, printed size, cropped wool\", \"family\": \"wall covering\", \"finish\": \"velvet flock\", \"key\": \"FlockWallpaper\", \"name\": \"Flock wallpaper\", \"profile\": {\"chartCm\": [21.0, 28.0, 0.092], \"coat\": 0.0, \"coverage\": 1.0, \"detail\": \"tufts\", \"formation\": [2, 2, 0], \"palette\": [\"241614\", \"593526\", \"944335\", \"b76547\"], \"repeat\": \"paired placements\", \"roughRange\": [0.74, 0.97], \"section\": \"panel\", \"sheen\": 0.82, \"technique\": \"floret\"}, \"source\": \"Flock wallpaper\", \"structure\": \"lozenge lattice with raised wool florets\"}";
createNode shadingEngine -n "StockFlockWallpaperSG";
	rename -uid "C16246AB-B24F-741B-4667-D0AA07ACEFC6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo1";
	rename -uid "F700033D-4B4B-B7B5-C691-70AF1534EA1C";
createNode polyPlane -n "polyPlane1";
	rename -uid "0DB57AFE-534A-12AB-AC9B-1E940B3D9E9B";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex1";
	rename -uid "E5A197B6-FA40-CECA-F6A9-18A5EE9275C1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.616 0 ;
	setAttr ".rs" 1039738620;
createNode polyMoveVertex -n "polyMoveVertex2";
	rename -uid "C9F250E5-4047-6308-9BA3-50B6F267C548";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.252 0 ;
	setAttr ".pvt" -type "float3" 0 -0.616 14 ;
	setAttr ".rs" 1333717646;
createNode polyMoveVertex -n "polyMoveVertex3";
	rename -uid "01EBF2EA-054D-5F0B-0735-198D1336F222";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.056 0 ;
	setAttr ".pvt" -type "float3" 0 -0.252 11.666667 ;
	setAttr ".rs" 1962820518;
createNode polyMoveVertex -n "polyMoveVertex4";
	rename -uid "6E6EE753-8A45-AE65-6339-4BA29053645A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.14 0 ;
	setAttr ".pvt" -type "float3" 0 0.056000002 -11.666666 ;
	setAttr ".rs" 38569825;
createNode multiplyDivide -n "StockFlockWallpaperReading";
	rename -uid "77F95346-FA4A-060D-6054-269D3BFE3F9E";
	setAttr ".i1" -type "float3" 0.055830993 0.8937456 1 ;
createNode fractal -n "StockPrintedWallpaperFormation";
	rename -uid "3E2EBFF4-6C43-3365-C212-D1A458CD4565";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPrintedWallpaperFormationChart";
	rename -uid "2BFAC7F4-F346-E5F6-CA55-708D387E7A0E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 3.7661977 2.5395637 ;
createNode fractal -n "StockPrintedWallpaperStriation";
	rename -uid "574C430E-584D-04EE-C32A-ACB4B82B894F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPrintedWallpaperStriationChart";
	rename -uid "8EC03343-6A4D-FD2F-2298-7AB2B7D33DB9";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 6 ;
	setAttr ".of" -type "float2" 4.2128386 2.8407357 ;
createNode fractal -n "StockPrintedWallpaperFibreTips";
	rename -uid "5EC5D73B-5E47-6EFB-2920-E5AA11D90427";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPrintedWallpaperFibreTipsChart";
	rename -uid "4BEBCA7B-6044-6457-5D3D-CE885F80D92B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 4.6594796 3.1419077 ;
createNode fractal -n "StockPrintedWallpaperFeltSide";
	rename -uid "34EF0CB2-4D46-70CC-737A-FF957239A1ED";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPrintedWallpaperFeltSideChart";
	rename -uid "3CB2A59E-794C-921A-4805-ED8C34D14AA7";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 216 104 ;
	setAttr ".of" -type "float2" 5.1061206 3.4430797 ;
createNode ramp -n "StockPrintedWallpaperFibreEnds";
	rename -uid "39BAA5F4-644F-00DE-1C43-FE8C3FE0EA8E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockPrintedWallpaperShortFibre";
	rename -uid "816EBB13-3645-7738-263C-EE8574B8A36F";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPrintedWallpaperShortFibre0";
	rename -uid "B255116C-2E4D-053D-F193-D280896FEB15";
	setAttr ".i2" 0.51;
createNode multDL -n "StockPrintedWallpaperShortFibre1";
	rename -uid "C211A73A-6641-B17D-7066-7499A43F489C";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPrintedWallpaperShortFibre2";
	rename -uid "A2A567AA-6446-2F51-E023-6B85657AE111";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockPrintedWallpaperOutlineSpacing";
	rename -uid "56B78B1B-4849-481F-EB70-44B93538C123";
	setAttr ".re" -type "float2" 2 4 ;
createNode ramp -n "StockPrintedWallpaperOutline";
	rename -uid "50F0AD21-424F-8A53-541E-D7802BEAAF01";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPrintedWallpaperButtonSpacing";
	rename -uid "21E215EC-8847-FD78-BF75-39B0FBC487EE";
	setAttr ".re" -type "float2" 2 4 ;
createNode ramp -n "StockPrintedWallpaperButton";
	rename -uid "A06B2B3A-4B4E-F203-07A9-A3A4F15C667F";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPrintedWallpaperPetalSpacing";
	rename -uid "DD659A3C-5B48-0369-E4B5-C5AC931BA64F";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0.19599999 0 ;
createNode ramp -n "StockPrintedWallpaperPetal";
	rename -uid "A95492F3-5941-D9C8-B6B8-D3A9A53E7B4C";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockPrintedWallpaperBudSpacing";
	rename -uid "E9D4FEFA-FC48-C768-13DA-E18F0662735C";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" -0.19599999 0 ;
createNode ramp -n "StockPrintedWallpaperBud";
	rename -uid "D76520CE-7049-FFEF-F088-A5B9CA0AD670";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockPrintedWallpaperLeaves";
	rename -uid "43C39409-7247-D744-D7DC-47902E25CBD1";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPrintedWallpaperLeaves0";
	rename -uid "8908ECCC-7342-D2F7-B5B4-3187200DD9F5";
	setAttr ".i2" 0.5;
createNode multDL -n "StockPrintedWallpaperLeaves1";
	rename -uid "663AF819-774B-4908-A0E9-1F848F225FD4";
	setAttr ".i2" 0.5;
createNode place2dTexture -n "StockPrintedWallpaperReedSpacing";
	rename -uid "B6221AF5-8148-138A-461C-6AAB86C839BD";
	setAttr ".re" -type "float2" 2 4 ;
createNode ramp -n "StockPrintedWallpaperReed";
	rename -uid "B7224059-B74D-B5F3-7459-7CA83BC6BFCB";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPrintedWallpaperThirdPetalSpacing";
	rename -uid "86B9DA52-A34D-704C-3EC6-6DAF585D158D";
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 0 0.214 ;
createNode ramp -n "StockPrintedWallpaperThirdPetal";
	rename -uid "952EC4C5-DF47-A7F4-B629-8EB790853FEA";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockPrintedWallpaperDrawing";
	rename -uid "8A841A8F-8E4F-6ECE-B530-5C8E08C5C9C9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperDrawing0";
	rename -uid "6D465AC6-4444-84AE-7960-EA9C9364044C";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPrintedWallpaperDrawing1";
	rename -uid "666FF59D-5D44-F827-26C9-23BFA27DF505";
	setAttr ".i2" 0.22;
createNode multDL -n "StockPrintedWallpaperDrawing2";
	rename -uid "816B0440-C346-46D2-6BDF-8FAE7895779C";
	setAttr ".i2" 0.12;
createNode multDL -n "StockPrintedWallpaperDrawing3";
	rename -uid "BFAD9485-904B-177B-2FB9-5E80E829E38C";
	setAttr ".i2" 0.1;
createNode ramp -n "StockPrintedWallpaperGroundBlock";
	rename -uid "FC770E0A-4841-ACBC-4E9F-2AB72D4A7796";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[2].ep" 0.29399999976158142;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.4699999988079071;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
createNode ramp -n "StockPrintedWallpaperKeyBlock";
	rename -uid "ECC94185-CF49-92AE-3F83-CEA4B173E1DF";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[1].ep" 0.56000000238418579;
	setAttr ".cel[1].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[2].ep" 0.63999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[3].ep" 0.76999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
createNode blendColors -n "StockPrintedWallpaperKeyColour";
	rename -uid "F39F87AA-7343-B2AA-9236-B7927BF95452";
createNode plusMinusAverage -n "StockPrintedWallpaperInkFilm";
	rename -uid "69D11A1A-3E48-A7F6-80FF-6B8950807BE9";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPrintedWallpaperInkFilm0";
	rename -uid "C7A96E70-9E46-2EB5-7EA1-53A430943201";
	setAttr ".i2" 0.21;
createNode multDL -n "StockPrintedWallpaperInkFilm1";
	rename -uid "64ACE5A8-6745-0FC8-933E-D4A26DE17519";
	setAttr ".i2" 0.79;
createNode plusMinusAverage -n "StockPrintedWallpaperImpression";
	rename -uid "09ACEB72-F74F-D1A7-5DA1-089930E2E749";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperImpression0";
	rename -uid "2AFA2DE1-954D-5925-7D45-47B3185D7EF5";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPrintedWallpaperImpression1";
	rename -uid "C3025C64-2747-E471-54CA-7588D4510C52";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPrintedWallpaperImpression2";
	rename -uid "88F51BE1-0741-A4B0-17BF-EFAFD118DE95";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPrintedWallpaperImpression3";
	rename -uid "AB451AC8-5240-3B89-61A0-4684E9159D42";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPrintedWallpaperContact";
	rename -uid "78F7294B-F640-F7A4-6BE2-8588BFA8614C";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperContact0";
	rename -uid "C9FD02D5-DE4E-2A08-AF15-BB906A7D57A8";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPrintedWallpaperContact1";
	rename -uid "6D754043-AD40-0793-8D67-4483DA637F04";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPrintedWallpaperContact2";
	rename -uid "DB7D570A-E14E-27EC-58C7-3E80DA1B95EE";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPrintedWallpaperContact3";
	rename -uid "AA078C2C-874E-9706-C3D7-08B0DA445E34";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPrintedWallpaperSizing";
	rename -uid "25FA117E-FB41-AA28-B830-D88E69249D59";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPrintedWallpaperSizing0";
	rename -uid "4F269B0B-7E45-53B5-7E38-288FD8693DBE";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPrintedWallpaperSizing1";
	rename -uid "957003DF-EC42-CFE6-A821-BB8ECD15F030";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPrintedWallpaperSizing2";
	rename -uid "A00F94F8-8D46-FA79-76FC-CD898D200636";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPrintedWallpaperSizing3";
	rename -uid "A2197E5C-DC43-683D-E37F-878C81C4B692";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPrintedWallpaperPigment";
	rename -uid "BD34F6C9-8442-7D1B-0E2B-ACBA1FB8296B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.039546236 0.030713445 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.056128491 0.12743768 0.090841711 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.38132602 0.34670407 0.14126329 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.72305512 0.57112485 0.25818285 ;
createNode ramp -n "StockPrintedWallpaperScatter";
	rename -uid "E836202F-914B-23F6-D9A9-74AE53CF4545";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode ramp -n "StockPrintedWallpaperSection";
	rename -uid "5136333F-DF46-09D3-5C00-71A631932EBE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockPrintedWallpaperStrike";
	rename -uid "47BB5765-4C4F-DEC1-DA3C-B58251437C19";
	setAttr ".bd" 0.012000000104308128;
createNode aiStandardSurface -n "StockPrintedWallpaper";
	rename -uid "DB1D340B-C74E-1FCC-075C-56B5407EFECF";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 19 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 26 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.079999998211860657;
	setAttr ".sheen_roughness" 0.45399999618530273;
	setAttr ".thin_walled" yes;
	setAttr ".coat_roughness" 0.51999998092651367;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rag paper, distemper, block pigment\", \"family\": \"wall covering\", \"finish\": \"two block impressions\", \"key\": \"PrintedWallpaper\", \"name\": \"Printed wallpaper\", \"profile\": {\"chartCm\": [19.0, 26.0, 0.012], \"coat\": 0.0, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [2, 4, 0], \"palette\": [\"233831\", \"436455\", \"a69f69\", \"ddc78b\"], \"repeat\": \"paired placements\", \"roughRange\": [0.52, 0.84], \"section\": \"panel\", \"sheen\": 0.08, \"technique\": \"slip\"}, \"source\": \"Printed wallpaper\", \"structure\": \"offset trefoil and counterchange on rolled pulp\"}";
createNode shadingEngine -n "StockPrintedWallpaperSG";
	rename -uid "E6A8D14C-904A-ED3B-2C4A-79BBDEB9E8AF";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo2";
	rename -uid "0043A094-DA40-E20F-B1A6-F6A03EE47B0E";
createNode polyPlane -n "polyPlane2";
	rename -uid "0AF21FF2-4A4E-93AD-DC71-B3AA27EDD443";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex5";
	rename -uid "E20F65D5-1840-5D58-4551-2D980BCC26E8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.572 0 ;
	setAttr ".rs" 1274661681;
createNode polyMoveVertex -n "polyMoveVertex6";
	rename -uid "0F3CB434-2340-A630-3083-1D997097702A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.23399999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 -0.57200003 13 ;
	setAttr ".rs" 1550240961;
createNode polyMoveVertex -n "polyMoveVertex7";
	rename -uid "2C63D23A-3841-81D9-0359-AABFBF7E11A7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.052000000000000005 0 ;
	setAttr ".pvt" -type "float3" 0 -0.234 10.833333 ;
	setAttr ".rs" 1066367314;
createNode polyMoveVertex -n "polyMoveVertex8";
	rename -uid "8D6CBC83-B040-A009-73C8-E597AFBC75D1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.13 0 ;
	setAttr ".pvt" -type "float3" 0 0.052000001 -10.833334 ;
	setAttr ".rs" 115340253;
createNode multiplyDivide -n "StockPrintedWallpaperReading";
	rename -uid "6AC84E91-EC44-0E68-DC46-4C953FFF1D07";
	setAttr ".i1" -type "float3" 0.97000003 0.83993238 1 ;
createNode fractal -n "StockEmbossedPaperFormation";
	rename -uid "4ABBD549-254E-FCE5-C630-18AB3014FF83";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockEmbossedPaperFormationChart";
	rename -uid "84D772A1-1A42-F524-3235-C8B34D21C9BF";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.93166161 0.62822354 ;
createNode fractal -n "StockEmbossedPaperStriation";
	rename -uid "53C75737-0D4B-97F9-DAA8-309D17E581E1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedPaperStriationChart";
	rename -uid "BE6E65CD-5B48-D464-A0D8-31A7DAD24B67";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 4 6 ;
	setAttr ".of" -type "float2" 1.3783026 0.92939556 ;
createNode fractal -n "StockEmbossedPaperFibreTips";
	rename -uid "9047590D-E248-40F8-E725-AD9A94714B86";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedPaperFibreTipsChart";
	rename -uid "F874F508-7949-817A-C171-AEBE3D871C12";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 276 318 ;
	setAttr ".of" -type "float2" 1.8249437 1.2305676 ;
createNode fractal -n "StockEmbossedPaperFeltSide";
	rename -uid "F038C2BE-EC4C-613B-2388-3C9B3E21B2E6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockEmbossedPaperFeltSideChart";
	rename -uid "DCF78F5D-3B41-543E-6B5E-489C09D1343B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 188 104 ;
	setAttr ".of" -type "float2" 2.2715845 1.5317396 ;
createNode ramp -n "StockEmbossedPaperFibreEnds";
	rename -uid "1E91FF46-EA45-8898-9DA3-E6BBA5841BBC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockEmbossedPaperShortFibre";
	rename -uid "5BDBA320-2F41-7B5F-C3BE-5C9634B7FE44";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockEmbossedPaperShortFibre0";
	rename -uid "27D682E5-2942-864B-57CD-2BA9D7D83A89";
	setAttr ".i2" 0.51;
createNode multDL -n "StockEmbossedPaperShortFibre1";
	rename -uid "254E881A-934F-85A7-E5F2-39A443F3EE38";
	setAttr ".i2" 0.32;
createNode multDL -n "StockEmbossedPaperShortFibre2";
	rename -uid "A040C204-3F4A-4BAC-57CC-15AC9EFB5D8A";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockEmbossedPaperOutlineSpacing";
	rename -uid "41B8550D-0147-0389-5383-71BFD62D0EE7";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "StockEmbossedPaperOutline";
	rename -uid "9A01EA0D-E145-749D-2F74-A296D6E587D3";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockEmbossedPaperButtonSpacing";
	rename -uid "62F6C6B8-D44D-041C-6F00-9CA4BDC2C60C";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "StockEmbossedPaperButton";
	rename -uid "A351F2E5-A748-7A4A-DDFD-A3919A0C19AD";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockEmbossedPaperPetalSpacing";
	rename -uid "8C2419DF-984E-C985-0743-108AC44E9276";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" 0.19599999 0 ;
createNode ramp -n "StockEmbossedPaperPetal";
	rename -uid "A90C3D84-194F-6B62-5A77-63B873F9FED7";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockEmbossedPaperBudSpacing";
	rename -uid "8FD54783-944E-4E56-C26D-FBAB9317E17A";
	setAttr ".re" -type "float2" 3 4 ;
	setAttr ".of" -type "float2" -0.19599999 0 ;
createNode ramp -n "StockEmbossedPaperBud";
	rename -uid "D06A5A79-774C-992F-1C28-B089AD557CCC";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockEmbossedPaperLeaves";
	rename -uid "C5A85F59-2648-0C2F-359A-E0A95FB51D4C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedPaperLeaves0";
	rename -uid "99D42392-164E-1832-C874-BFB0A25ADB17";
	setAttr ".i2" 0.5;
createNode multDL -n "StockEmbossedPaperLeaves1";
	rename -uid "2F80D0C8-F349-2237-3CD7-1CAFAEFF4F5D";
	setAttr ".i2" 0.5;
createNode place2dTexture -n "StockEmbossedPaperReedSpacing";
	rename -uid "EFC79FEF-FB4F-BF48-8F37-88A84D95F080";
	setAttr ".re" -type "float2" 3 4 ;
createNode ramp -n "StockEmbossedPaperReed";
	rename -uid "4333C64D-BA45-A1C8-5DA5-57B1B0306A21";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode plusMinusAverage -n "StockEmbossedPaperPress";
	rename -uid "89301EC8-3B41-83C2-4A9E-31932472B8D6";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockEmbossedPaperPress0";
	rename -uid "6EF6953F-AF42-3BC7-CFF1-5DADE7C3A5FF";
	setAttr ".i2" 0.41;
createNode multDL -n "StockEmbossedPaperPress1";
	rename -uid "395FF24F-874F-E2C7-4616-1F989262D441";
	setAttr ".i2" 0.53;
createNode multDL -n "StockEmbossedPaperPress2";
	rename -uid "D4D59CCB-5344-A19E-33D3-AFB2533083FA";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEmbossedPaperImpression";
	rename -uid "7DB8CA2E-A847-DA50-E6F2-83AE96014FD6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedPaperImpression0";
	rename -uid "ED53C5F5-2249-09A9-95EC-2A9E5447C160";
	setAttr ".i2" 0.7;
createNode multDL -n "StockEmbossedPaperImpression1";
	rename -uid "AC0752C8-7148-E3CF-A372-1F996D7D76D7";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedPaperImpression2";
	rename -uid "15C58175-E74C-5827-C5CD-1A8455E3D664";
	setAttr ".i2" 0.1;
createNode multDL -n "StockEmbossedPaperImpression3";
	rename -uid "8C8A426E-D94A-E23F-769B-CFAA7C661F3E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEmbossedPaperContact";
	rename -uid "5AA71213-9D45-B7B7-3D4B-9EA82FE56ADF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedPaperContact0";
	rename -uid "6335087D-DF4B-89BB-C9A1-CEBF55DB773B";
	setAttr ".i2" 0.66;
createNode multDL -n "StockEmbossedPaperContact1";
	rename -uid "089956FF-F34C-9903-2888-388DF6BB5A53";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedPaperContact2";
	rename -uid "854523F4-574F-5967-48AD-8CA44EAAB340";
	setAttr ".i2" 0.17;
createNode multDL -n "StockEmbossedPaperContact3";
	rename -uid "CBA0B840-DC45-DC32-4CD8-2698FA99E30D";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockEmbossedPaperSizing";
	rename -uid "A09D7892-1140-3132-AA12-68A7DF220814";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedPaperSizing0";
	rename -uid "1222FA69-CA4C-6397-A4AD-2E98CB9B0A05";
	setAttr ".i2" 0.56;
createNode multDL -n "StockEmbossedPaperSizing1";
	rename -uid "708C940B-434D-A2B1-EB28-2CA373B638BE";
	setAttr ".i2" 0.23;
createNode multDL -n "StockEmbossedPaperSizing2";
	rename -uid "94399EB6-5B4E-A54D-23E7-7DA32590F089";
	setAttr ".i2" 0.13;
createNode multDL -n "StockEmbossedPaperSizing3";
	rename -uid "7570DF7D-354A-C78B-BEE4-F4A3A3C61353";
	setAttr ".i2" 0.08;
createNode ramp -n "StockEmbossedPaperPigment";
	rename -uid "28409218-134E-E60E-50B9-31BF10BC6BB5";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.082282707 0.051269457 0.031896032 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.28314874 0.17788842 0.08021982 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.49102086 0.3712377 0.19120169 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.76052451 0.62396038 0.31854677 ;
createNode ramp -n "StockEmbossedPaperScatter";
	rename -uid "68F1F536-3F4F-E2CA-151F-F8941001A93D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66500002 0.66500002 0.66500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.51999998 0.51999998 0.51999998 ;
createNode ramp -n "StockEmbossedPaperSection";
	rename -uid "6006D7C6-0642-A60C-B8F9-8389ACA55038";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockEmbossedPaperStrike";
	rename -uid "4894115C-7C49-5D92-5A29-6A9F606A3E19";
	setAttr ".bd" 0.094999998807907104;
createNode aiStandardSurface -n "StockEmbossedPaper";
	rename -uid "AAC0141C-EB45-5CCF-B0B4-82ABEB6C2589";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 12 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 18 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.090000003576278687;
	setAttr ".sheen_roughness" 0.4595000147819519;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.10000000149011612;
	setAttr ".coat_roughness" 0.51999998092651367;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"rag pulp, ground colour\", \"family\": \"wall covering\", \"finish\": \"moulded face\", \"key\": \"EmbossedPaper\", \"name\": \"Embossed paper\", \"profile\": {\"chartCm\": [12.0, 18.0, 0.095], \"coat\": 0.1, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [3, 4, 0], \"palette\": [\"514032\", \"917550\", \"baa479\", \"e2cf99\"], \"repeat\": \"paired placements\", \"roughRange\": [0.52, 0.81], \"section\": \"panel\", \"sheen\": 0.09, \"technique\": \"boss\"}, \"source\": \"Embossed paper\", \"structure\": \"pressed oval bosses with doubled roundels\"}";
createNode shadingEngine -n "StockEmbossedPaperSG";
	rename -uid "B80FEA15-E340-F2D2-6743-EE924CBDABE3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo3";
	rename -uid "DE3E8097-7440-5907-9AEF-DE950FA12388";
createNode polyPlane -n "polyPlane3";
	rename -uid "3797ED9B-414A-7506-3336-B487B9A4B553";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex9";
	rename -uid "F298DDEE-1849-A95C-FF15-19ADAE0CB358";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.39599999999999996 0 ;
	setAttr ".rs" 948431908;
createNode polyMoveVertex -n "polyMoveVertex10";
	rename -uid "3DE77EA4-1D4C-1C8C-AD21-9CA39A0E11FA";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.16199999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.396 9 ;
	setAttr ".rs" 1114952859;
createNode polyMoveVertex -n "polyMoveVertex11";
	rename -uid "3FB76B4C-EC47-547E-F82C-38BA1A776C88";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.036000000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 -0.162 7.5 ;
	setAttr ".rs" 1657771539;
createNode polyMoveVertex -n "polyMoveVertex12";
	rename -uid "B1649899-F045-C28A-ADF8-7B9511BA3919";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.09 0 ;
	setAttr ".pvt" -type "float3" 0 0.035999998 -7.5 ;
	setAttr ".rs" 140320494;
createNode multiplyDivide -n "StockEmbossedPaperReading";
	rename -uid "A867EF36-2B40-FD4B-1744-DF966B4A98A7";
	setAttr ".i1" -type "float3" 0.071410693 0.78654927 1 ;
createNode fractal -n "StockLincrustaFormation";
	rename -uid "D2328851-B94D-ED5F-474A-1E999B89F8E1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockLincrustaFormationChart";
	rename -uid "D6755719-3A46-8935-2549-A9B2E7813C5B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.9599297 1.9958936 ;
createNode fractal -n "StockLincrustaStriation";
	rename -uid "C992C3D6-4A45-EC7A-F0A1-DD868AA28893";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLincrustaStriationChart";
	rename -uid "37283027-D940-FCE8-7560-3A9361AA2A63";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 3.4065707 2.2970657 ;
createNode fractal -n "StockLincrustaFibreTips";
	rename -uid "F319E405-664F-123E-D81D-68A29EA5B2DF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLincrustaFibreTipsChart";
	rename -uid "CE1072FC-DE45-7840-691A-2B86E02A4209";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 3.8532116 2.5982378 ;
createNode fractal -n "StockLincrustaCrushedDust";
	rename -uid "A038EBFE-4741-EDB8-2ABB-30B68E88A8A7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLincrustaCrushedDustChart";
	rename -uid "BDB2A634-6242-A71A-6F86-04A68157DDDA";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 4.2998528 2.8994095 ;
createNode ramp -n "StockLincrustaMineralEdges";
	rename -uid "35FD242D-4D43-3707-1648-B986FB8FE8DD";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockLincrustaFines";
	rename -uid "D998ECA1-634E-4BD2-A063-1C8949A4817E";
createNode place2dTexture -n "StockLincrustaOutlineSpacing";
	rename -uid "D70AC0D1-7640-F818-6078-BDA7F0C41895";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockLincrustaOutline";
	rename -uid "BA96EFAA-0C45-2554-81EB-51997D9484F2";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockLincrustaButtonSpacing";
	rename -uid "8264FC74-D248-A164-3D7E-90B40C328401";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockLincrustaButton";
	rename -uid "34FAA286-224D-EB09-8930-D68352A8AB99";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockLincrustaPetalSpacing";
	rename -uid "65EA2681-324D-605E-033E-5C823D08C45F";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.19599999 0 ;
createNode ramp -n "StockLincrustaPetal";
	rename -uid "433E96B9-9E4E-7099-7EB5-8A8B2C2F6082";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockLincrustaBudSpacing";
	rename -uid "A56A845F-3C4E-1DD8-F5F5-B1ABAC4F5D89";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.19599999 0 ;
createNode ramp -n "StockLincrustaBud";
	rename -uid "5AA55D4B-3C4F-A721-9967-4491B085C5AB";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockLincrustaLeaves";
	rename -uid "359811FA-6B41-72AA-5B8A-7D9978EB9E3A";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockLincrustaLeaves0";
	rename -uid "BE606B66-8544-2926-C76E-0FBB2391C7CF";
	setAttr ".i2" 0.5;
createNode multDL -n "StockLincrustaLeaves1";
	rename -uid "805093C5-674A-1724-28C3-108B38D4919D";
	setAttr ".i2" 0.5;
createNode place2dTexture -n "StockLincrustaReedSpacing";
	rename -uid "0CA6768C-C14A-1D42-3C6B-26B7CFCB85B9";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockLincrustaReed";
	rename -uid "5555D3B6-8B40-5139-9C81-C38A6D6145DC";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockLincrustaSouthSpacing";
	rename -uid "00E2F7CD-4D4C-A8DC-1FC2-0EBD802B65A7";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0 -0.25 ;
createNode ramp -n "StockLincrustaSouth";
	rename -uid "AF1AB873-DF4E-AA77-C424-09A0FEDDF7B9";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockLincrustaNorthSpacing";
	rename -uid "49978347-4749-A6FC-22DE-6AB37421FE2F";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0 0.25 ;
createNode ramp -n "StockLincrustaNorth";
	rename -uid "5CB8C11C-C340-4731-DEF6-C78A0A676637";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockLincrustaQuatrefoil";
	rename -uid "EF46C266-CB4F-CBB7-E23C-9389640157D1";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockLincrustaQuatrefoil0";
	rename -uid "C2DBB8D4-9842-32F6-8AEF-77A4EAAD0267";
	setAttr ".i2" 0.5;
createNode multDL -n "StockLincrustaQuatrefoil1";
	rename -uid "FA76672F-FC49-2CBC-996F-58827BA97733";
	setAttr ".i2" 0.25;
createNode multDL -n "StockLincrustaQuatrefoil2";
	rename -uid "A2D98E06-5B49-0362-545A-5D9AEF2A5DC9";
	setAttr ".i2" 0.25;
createNode plusMinusAverage -n "StockLincrustaRaisedPanel";
	rename -uid "C280183A-9647-05BA-7E8C-3DA49BD51ED1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaRaisedPanel0";
	rename -uid "8EBF8BCE-B14E-1F0B-CBB8-A88D6E21E929";
	setAttr ".i2" 0.27;
createNode multDL -n "StockLincrustaRaisedPanel1";
	rename -uid "5D95100E-B045-9AB4-0A75-1B8ADD8F548C";
	setAttr ".i2" 0.39;
createNode multDL -n "StockLincrustaRaisedPanel2";
	rename -uid "B656F651-4D48-B09E-B0CC-BE90E31B0B59";
	setAttr ".i2" 0.19;
createNode multDL -n "StockLincrustaRaisedPanel3";
	rename -uid "24F104E1-0741-6B1A-7A00-568104F06904";
	setAttr ".i2" 0.15;
createNode plusMinusAverage -n "StockLincrustaGlaze";
	rename -uid "A1BD4311-0940-9EF7-7926-E79B4591FC80";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockLincrustaGlaze0";
	rename -uid "CEF67280-8047-696A-CE6D-4EA7B3A95A75";
	setAttr ".i2" 0.53;
createNode multDL -n "StockLincrustaGlaze1";
	rename -uid "C172D8CA-1A4C-5E34-B5AB-38B6F4B42F88";
	setAttr ".i2" 0.47;
createNode ramp -n "StockLincrustaRelief";
	rename -uid "A9B10D54-FD4F-3202-3C04-958BDBF67D6F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.15000000596046448;
	setAttr ".cel[0].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[1].ep" 0.28999999165534973;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.43999999761581421;
	setAttr ".cel[2].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[3].ep" 0.62999999523162842;
	setAttr ".cel[3].ec" -type "float3" 0.98000002 0.98000002 0.98000002 ;
createNode plusMinusAverage -n "StockLincrustaImpression";
	rename -uid "1DCBF8FA-E342-6FF8-F47D-D69C3F50A158";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaImpression0";
	rename -uid "9363D13F-4B45-4824-F540-46980BB43ED8";
	setAttr ".i2" 0.7;
createNode multDL -n "StockLincrustaImpression1";
	rename -uid "E6736576-6A44-2B9C-6860-67B139A88168";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLincrustaImpression2";
	rename -uid "D327D73D-4548-8DD3-8A8B-79A07A85FBEB";
	setAttr ".i2" 0.1;
createNode multDL -n "StockLincrustaImpression3";
	rename -uid "CE4259F3-2149-C90F-0D48-9881C4066BA2";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockLincrustaContact";
	rename -uid "497061B3-6E40-B8C6-F828-9BA95D99DAA1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaContact0";
	rename -uid "BF594952-B140-3012-8DCD-EF84BC393271";
	setAttr ".i2" 0.66;
createNode multDL -n "StockLincrustaContact1";
	rename -uid "48613571-F444-DFE5-DC43-659EBB49B074";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLincrustaContact2";
	rename -uid "80BBE85F-3040-C187-9C9B-E3A190824325";
	setAttr ".i2" 0.17;
createNode multDL -n "StockLincrustaContact3";
	rename -uid "662C18AC-9349-08D3-7A18-ED9C3FFBA8DB";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockLincrustaSizing";
	rename -uid "57B652E8-C146-B9DD-FB9A-18B57519500A";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLincrustaSizing0";
	rename -uid "2620DA26-9C48-3E08-5564-09A9CFE3879B";
	setAttr ".i2" 0.56;
createNode multDL -n "StockLincrustaSizing1";
	rename -uid "78AAA01D-7940-F6D2-F33A-04A4EC4F46E2";
	setAttr ".i2" 0.23;
createNode multDL -n "StockLincrustaSizing2";
	rename -uid "01EFA8B3-6D4E-7792-ACEF-E8A8C0E6520F";
	setAttr ".i2" 0.13;
createNode multDL -n "StockLincrustaSizing3";
	rename -uid "CD2D9453-8F43-8166-649E-978DDEC67C45";
	setAttr ".i2" 0.08;
createNode ramp -n "StockLincrustaPigment";
	rename -uid "81467398-BD4E-9A14-57B5-7D8DD8A3B4D4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.023153367 0.029556835 0.024157632 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.076185383 0.10461649 0.070360094 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.19806932 0.25015828 0.11443537 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.41254261 0.41254261 0.20155625 ;
createNode ramp -n "StockLincrustaScatter";
	rename -uid "CAD4E9C3-D747-E0F2-FE84-D3B8E7210CC6";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.64999998 0.64999998 0.64999998 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.33000001 0.33000001 0.33000001 ;
createNode ramp -n "StockLincrustaSection";
	rename -uid "80D130F2-F444-693F-7B1F-5095592AB4B8";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockLincrustaStrike";
	rename -uid "B7ED1BE5-244D-3546-B471-FF96AED7D670";
	setAttr ".bd" 0.31000000238418579;
createNode aiStandardSurface -n "StockLincrusta";
	rename -uid "06B99CA2-8040-0F58-56D4-7EA3FA3EDF46";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 22 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 22 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.37000000476837158;
	setAttr ".coat_roughness" 0.33000001311302185;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"oxidised linseed binder, wood flour, backing\", \"family\": \"wall covering\", \"finish\": \"painted and glazed\", \"key\": \"Lincrusta\", \"name\": \"Lincrusta\", \"profile\": {\"chartCm\": [22.0, 22.0, 0.31], \"coat\": 0.37, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [2, 2, 0], \"palette\": [\"2a302b\", \"4e5b4b\", \"7b895f\", \"acac7c\"], \"repeat\": \"paired placements\", \"roughRange\": [0.33, 0.65], \"section\": \"panel\", \"sheen\": 0.02, \"technique\": \"tudor\"}, \"source\": \"Lincrusta\", \"structure\": \"rolled relief of cruciform bosses with four leaves\"}";
createNode shadingEngine -n "StockLincrustaSG";
	rename -uid "96FB879D-C54B-AEE0-B29A-C997FFD55F02";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo4";
	rename -uid "F70E2FC5-FE48-F257-FFE5-978977E435A7";
createNode polyPlane -n "polyPlane4";
	rename -uid "B4564803-8341-02CF-4A4C-50BD8C6549B0";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex13";
	rename -uid "6F491F5B-0841-BD5C-6635-9994F3D59855";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.484 0 ;
	setAttr ".rs" 950918269;
createNode polyMoveVertex -n "polyMoveVertex14";
	rename -uid "4B8D5A58-C34C-86A0-B0FF-6189F2A5A7B1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.19799999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.484 11 ;
	setAttr ".rs" 2098510663;
createNode polyMoveVertex -n "polyMoveVertex15";
	rename -uid "833608B2-2044-B2B8-3803-87808F486746";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.044 0 ;
	setAttr ".pvt" -type "float3" 0 -0.198 9.166667 ;
	setAttr ".rs" 1004434457;
createNode polyMoveVertex -n "polyMoveVertex16";
	rename -uid "CF55B4CB-384C-4E65-5E8F-8395CFE63C4A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.11 0 ;
	setAttr ".pvt" -type "float3" 0 0.044 -9.1666679 ;
	setAttr ".rs" 706610271;
createNode multiplyDivide -n "StockLincrustaReading";
	rename -uid "0584FB51-FD4B-7909-735F-14BDFD44537A";
	setAttr ".i1" -type "float3" 0.029999999 0.64807707 1 ;
createNode fractal -n "StockPaintedFloorclothFormation";
	rename -uid "5C4E7680-2446-5537-25BF-A6831CCDAC2C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPaintedFloorclothFormationChart";
	rename -uid "CDEE863B-F042-15E5-D66B-098BFE2557F6";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.1899194 0.80236787 ;
createNode fractal -n "StockPaintedFloorclothStriation";
	rename -uid "9DA7EA06-524F-7EA6-6A22-92819F8C63B1";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPaintedFloorclothStriationChart";
	rename -uid "7946F235-104E-CD2C-602A-FCB24C464842";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 1.6365603 1.1035398 ;
createNode fractal -n "StockPaintedFloorclothFibreTips";
	rename -uid "C15FD7E8-1042-F8C7-3BD1-C495F8846778";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPaintedFloorclothFibreTipsChart";
	rename -uid "6E975273-F549-F700-41DF-7AAF152636D8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 2.0832014 1.4047118 ;
createNode place2dTexture -n "StockPaintedFloorclothLoomEndSpacing";
	rename -uid "03123167-644A-FE07-EBFA-0299053131F0";
	setAttr ".re" -type "float2" 318 1 ;
createNode ramp -n "StockPaintedFloorclothLoomEnd";
	rename -uid "4FE877C1-0042-3B93-A18D-8FBE7BA2A289";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPaintedFloorclothLoomPickSpacing";
	rename -uid "2EFD97CC-FC42-119A-1B2F-0B81E2704495";
	setAttr ".re" -type "float2" 1 318 ;
createNode ramp -n "StockPaintedFloorclothLoomPick";
	rename -uid "5F784861-FB40-F1F1-E211-16B8B16595D5";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift0Spacing";
	rename -uid "0EF0722F-904F-B150-57F5-C09E6E43813A";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift0";
	rename -uid "F2278FDD-754C-5758-A671-EB9BEDF15A30";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift1Spacing";
	rename -uid "B3C4685D-DC48-6682-6445-FD92B1DE2022";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift1";
	rename -uid "DA9167EE-8145-EBD0-2953-119326CEC840";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift2Spacing";
	rename -uid "B856CA9A-C345-4C21-6241-36AA2019717A";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift2";
	rename -uid "1C7EA8A5-2D4F-5824-C1B0-D3BE67BE39B0";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillLift3Spacing";
	rename -uid "2C5AD711-AB48-9B89-06D1-99AA3BB520F7";
	setAttr ".re" -type "float2" 80 1 ;
createNode ramp -n "StockPaintedFloorclothTwillLift3";
	rename -uid "10FBC0B1-4D4A-7ACB-B3E3-37A40E85DA23";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockPaintedFloorclothTwillShuttleSpacing";
	rename -uid "B2A82A6C-874D-EFC1-61A2-43B7C0577240";
	setAttr ".re" -type "float2" 1 80 ;
createNode ramp -n "StockPaintedFloorclothTwillShuttle";
	rename -uid "B1104E1B-4748-BA30-B343-E9B06841089B";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockPaintedFloorclothFloat";
	rename -uid "E87B3AEE-314E-2A13-3797-048E8CA66E88";
createNode plusMinusAverage -n "StockPaintedFloorclothThread";
	rename -uid "B3B5EA37-7F4A-BB39-CE37-0EB21F4F25F7";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPaintedFloorclothThread0";
	rename -uid "A1D1A78D-714A-3F36-8FC7-649BDE899225";
	setAttr ".i2" 0.65;
createNode multDL -n "StockPaintedFloorclothThread1";
	rename -uid "F8A66BA9-B942-8A5F-A82E-DE86BABA171F";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockPaintedFloorclothMosaicSpacing";
	rename -uid "F7602DFE-3F40-5A07-4BFA-C4A47D7CE8FA";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPaintedFloorclothMosaic";
	rename -uid "090F9067-BC43-E323-CECA-918F256D6B9A";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPaintedFloorclothToolSpacing";
	rename -uid "C81AB2DB-DC4D-092A-209D-51B4B15D5AFF";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPaintedFloorclothTool";
	rename -uid "FBBEC61C-2E42-4E8C-2A5A-CD8B55C11EC1";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.2800000011920929;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.41999998688697815;
	setAttr ".cel[3].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[4].ep" 0.44999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockPaintedFloorclothInsertSpacing";
	rename -uid "F59E707D-F043-2BF7-2DF4-AD9C69FE8CCF";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockPaintedFloorclothInsert";
	rename -uid "57B12E39-3540-02A7-813F-49AFF4246A17";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode plusMinusAverage -n "StockPaintedFloorclothBlock";
	rename -uid "C40E002C-3141-10E7-15EE-DDBDAB3D74ED";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPaintedFloorclothBlock0";
	rename -uid "E018ED4A-F84B-4932-B0A2-8AB74A3C21C9";
	setAttr ".i2" 0.38;
createNode multDL -n "StockPaintedFloorclothBlock1";
	rename -uid "573A5A9A-D949-27D3-0DD1-F29CE0A3E4D9";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPaintedFloorclothBlock2";
	rename -uid "2FD1676A-2746-96BA-7BA8-91A7AAC86931";
	setAttr ".i2" 0.45;
createNode ramp -n "StockPaintedFloorclothBorder";
	rename -uid "0876A9AD-BD4B-AFBA-90CD-9B846BC17E78";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.15999999642372131;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.56999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode plusMinusAverage -n "StockPaintedFloorclothCanvas";
	rename -uid "F98E9DAB-504A-02C7-74EF-B2B3963BAF9B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPaintedFloorclothCanvas0";
	rename -uid "A8AAAD4F-7541-F8F4-21A3-1BA34DFBEBF1";
	setAttr ".i2" 0.71;
createNode multDL -n "StockPaintedFloorclothCanvas1";
	rename -uid "883739B4-D345-CA88-0BE7-36B481DE2A2C";
	setAttr ".i2" 0.29;
createNode plusMinusAverage -n "StockPaintedFloorclothImpression";
	rename -uid "38B4DF52-7247-E792-F904-9CA4E7E859AF";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPaintedFloorclothImpression0";
	rename -uid "C6B8E02F-A64A-4366-0FB4-3581F68BE2D2";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPaintedFloorclothImpression1";
	rename -uid "056A2116-5246-B61D-BEEB-E5BE5DA290F5";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPaintedFloorclothImpression2";
	rename -uid "8238C329-C04E-0671-1ABF-E68364BD0B3F";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPaintedFloorclothImpression3";
	rename -uid "5DDCB1B6-1044-60EF-824F-5EB14B90C143";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPaintedFloorclothContact";
	rename -uid "B2485A18-D84A-AE17-5943-6E8EFDDBFE64";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPaintedFloorclothContact0";
	rename -uid "A2728F04-6440-2820-250F-C6A792C1E9C0";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPaintedFloorclothContact1";
	rename -uid "4842FB2F-D549-C5E0-2503-929D2EB240CB";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPaintedFloorclothContact2";
	rename -uid "2C794ACD-A044-D313-3DE6-F387E5AB1012";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPaintedFloorclothContact3";
	rename -uid "28C80B99-564C-61A4-A064-838BE52CEA4F";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPaintedFloorclothSizing";
	rename -uid "2B9D64A2-BB40-D802-C89C-17B4AC38CB1B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPaintedFloorclothSizing0";
	rename -uid "57AEFF00-464C-A81B-FEA8-17A524A3DD8B";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPaintedFloorclothSizing1";
	rename -uid "44FBEF88-A44D-B020-B131-2ABBB824B0AD";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPaintedFloorclothSizing2";
	rename -uid "D3AE402F-0842-A4AA-0B3B-F18C9E5CEB68";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPaintedFloorclothSizing3";
	rename -uid "876156F2-D046-BCAD-6894-9086E0439306";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPaintedFloorclothPigment";
	rename -uid "FCE5049A-DC48-F8F3-540D-F2B4850FA65F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.016807375 0.012983033 0.010329823 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.12213878 0.042311411 0.020288562 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.43415365 0.18447499 0.08021982 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.65140563 0.47932017 0.22696587 ;
createNode ramp -n "StockPaintedFloorclothScatter";
	rename -uid "30396262-D141-860A-6D2F-0BB623861D6B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.58999997 0.58999997 0.58999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
createNode ramp -n "StockPaintedFloorclothSection";
	rename -uid "5CD01620-BE4A-845C-3028-EC98EBCD3D8D";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockPaintedFloorclothStrike";
	rename -uid "E69128BE-924B-CA7D-A44D-CAA08E68BBA7";
	setAttr ".bd" 0.032999999821186066;
createNode aiStandardSurface -n "StockPaintedFloorcloth";
	rename -uid "DC28F585-F349-C937-8E04-8FA43011FC19";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 24 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 24 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.039999999105930328;
	setAttr ".sheen_roughness" 0.43200001120567322;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.43999999761581421;
	setAttr ".coat_roughness" 0.25999999046325684;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"hemp canvas, oil ground, coloured blocks\", \"family\": \"floor covering\", \"finish\": \"burnished oil colour\", \"key\": \"PaintedFloorcloth\", \"name\": \"Painted floorcloth\", \"profile\": {\"chartCm\": [24.0, 24.0, 0.033], \"coat\": 0.44, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [2, 2, 0], \"palette\": [\"231e1a\", \"623a27\", \"b07750\", \"d3b883\"], \"repeat\": \"paired placements\", \"roughRange\": [0.26, 0.59], \"section\": \"floor\", \"sheen\": 0.04, \"technique\": \"octagon\"}, \"source\": \"Painted floorcloth\", \"structure\": \"printed octagon over flattened warp and filling\"}";
createNode shadingEngine -n "StockPaintedFloorclothSG";
	rename -uid "94833022-1542-9DC5-5DAF-DEBE347B8AB2";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo5";
	rename -uid "5CC24196-3B4A-6E34-35A6-C586270F7C22";
createNode polyPlane -n "polyPlane5";
	rename -uid "7C64A340-D64F-D9C9-3A86-238E644C9531";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex17";
	rename -uid "0E518CF4-7E46-D3A2-0E8C-2CAD709521C0";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.048 0 ;
	setAttr ".rs" 957660206;
createNode polyMoveVertex -n "polyMoveVertex18";
	rename -uid "11E9AC74-A043-82A2-38EA-B990376B4792";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.048 0 ;
	setAttr ".pvt" -type "float3" 0 -0.048 12 ;
	setAttr ".rs" 1596137261;
createNode multiplyDivide -n "StockPaintedFloorclothReading";
	rename -uid "1681B5A0-994D-6C60-4570-539CEB17DA8A";
	setAttr ".i1" -type "float3" 0.032198053 0.58630908 1 ;
createNode fractal -n "StockKamptuliconFormation";
	rename -uid "14205D52-8346-3925-DBB2-B19C6DD47CBD";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockKamptuliconFormationChart";
	rename -uid "E755101A-CE41-0935-8AF0-3682F303ECCE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.5804554 1.065708 ;
createNode fractal -n "StockKamptuliconStriation";
	rename -uid "8DAE5A22-FD49-CF79-81B7-8C9C2C9B9903";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconStriationChart";
	rename -uid "1C5E39F3-994C-3A67-412D-9DAF256D4342";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 16 ;
	setAttr ".of" -type "float2" 2.0270965 1.3668801 ;
createNode fractal -n "StockKamptuliconFibreTips";
	rename -uid "812084FB-084E-A73B-5684-EB94DD180ECE";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconFibreTipsChart";
	rename -uid "A2310C1B-A544-C959-9E8F-41AB6EA05559";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 136 176 ;
	setAttr ".of" -type "float2" 2.4737375 1.6680521 ;
createNode fractal -n "StockKamptuliconCrushedDust";
	rename -uid "1CDEA2D3-E24D-3333-7A0A-77999A4B11CF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconCrushedDustChart";
	rename -uid "71C13D4A-C740-8A3B-FAEE-D884D77C8A00";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 44 72 ;
	setAttr ".of" -type "float2" 2.9203784 1.9692241 ;
createNode ramp -n "StockKamptuliconMineralEdges";
	rename -uid "ADD610E7-1E44-CC55-0B24-BBA031A8D01A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockKamptuliconFines";
	rename -uid "4CCA06D8-954B-84D2-C67A-F08E68DD6081";
createNode ramp -n "StockKamptuliconRubber";
	rename -uid "9103BDDC-1345-BE05-F80A-E7A3793E70B4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.090000003576278687;
	setAttr ".cel[0].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.30000001192092896;
	setAttr ".cel[2].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[3].ep" 0.55000001192092896;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
createNode fractal -n "StockKamptuliconPressedCork";
	rename -uid "18D4D35F-BD4E-8CAA-94C6-D4B4ACFE219E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockKamptuliconPressedCorkChart";
	rename -uid "6C73818F-7440-4BF2-3740-18A1AC29DC09";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 8 ;
	setAttr ".of" -type "float2" 3.3670194 2.270396 ;
createNode ramp -n "StockKamptuliconCorkCut";
	rename -uid "15597B62-D54B-A2D4-7143-A28056733F07";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.039999999105930328;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.75999999 0.75999999 0.75999999 ;
	setAttr ".cel[3].ep" 0.51999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
createNode plusMinusAverage -n "StockKamptuliconBlend";
	rename -uid "776B124C-0348-C09D-4234-2CA9FF9A4CDD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockKamptuliconBlend0";
	rename -uid "815DDADB-EE4D-0005-B0EE-CFAF066EA176";
	setAttr ".i2" 0.47;
createNode multDL -n "StockKamptuliconBlend1";
	rename -uid "55B0273B-1749-5B82-3843-FAA00B8C3C16";
	setAttr ".i2" 0.53;
createNode blendColors -n "StockKamptuliconRolledMix";
	rename -uid "A033E7ED-E34D-3F99-7E92-C19ED110BC72";
createNode plusMinusAverage -n "StockKamptuliconImpression";
	rename -uid "93A12C7D-C343-B9FE-88C2-0C94803D1D52";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockKamptuliconImpression0";
	rename -uid "990CE113-7741-AAF3-96C7-388A1A6C9D05";
	setAttr ".i2" 0.7;
createNode multDL -n "StockKamptuliconImpression1";
	rename -uid "A5C76356-0C4C-31A0-9FCF-1BB6C5D864C7";
	setAttr ".i2" 0.14;
createNode multDL -n "StockKamptuliconImpression2";
	rename -uid "33BC0ACA-7041-03BB-6F74-F99D12446580";
	setAttr ".i2" 0.1;
createNode multDL -n "StockKamptuliconImpression3";
	rename -uid "48893205-F342-2D71-2BA9-619459C7C091";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockKamptuliconContact";
	rename -uid "C246173F-344E-C1B5-0215-FB907B035B8E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockKamptuliconContact0";
	rename -uid "1B4E3E9F-0847-A191-3C19-FEBE8E3E6E70";
	setAttr ".i2" 0.66;
createNode multDL -n "StockKamptuliconContact1";
	rename -uid "CBFB3B0D-0C4C-5190-8647-4BB33CAE6576";
	setAttr ".i2" 0.14;
createNode multDL -n "StockKamptuliconContact2";
	rename -uid "B68DC260-3346-6733-C85A-B7AEB80C8ACB";
	setAttr ".i2" 0.17;
createNode multDL -n "StockKamptuliconContact3";
	rename -uid "EC779906-B147-B193-AF38-E1AA489A4F60";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockKamptuliconSizing";
	rename -uid "995E6850-3641-E0F3-B456-478981E7E981";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockKamptuliconSizing0";
	rename -uid "927FB9FE-E74F-6BA4-41F6-31BFC285D407";
	setAttr ".i2" 0.56;
createNode multDL -n "StockKamptuliconSizing1";
	rename -uid "67DF3269-7242-20FF-8768-FE8F2D25204F";
	setAttr ".i2" 0.23;
createNode multDL -n "StockKamptuliconSizing2";
	rename -uid "6C4F4713-F146-FBE4-894A-96914D228FEA";
	setAttr ".i2" 0.13;
createNode multDL -n "StockKamptuliconSizing3";
	rename -uid "9DC82544-5342-88EF-1F10-0DBFD4A2BE1B";
	setAttr ".i2" 0.08;
createNode ramp -n "StockKamptuliconPigment";
	rename -uid "7562DC76-7E46-9D45-C56C-0CA864511602";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.015208514 0.011612245 0.0080231931 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.08021982 0.048171826 0.029556835 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.23455058 0.13843161 0.064803265 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.43965718 0.27889428 0.14412847 ;
createNode ramp -n "StockKamptuliconScatter";
	rename -uid "AFDE92C9-CF48-B65F-FD85-3AA5DD3CC567";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.47 0.47 0.47 ;
createNode ramp -n "StockKamptuliconSection";
	rename -uid "FC5F07E2-8B4D-FBE1-10F7-FBB06D6A6232";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockKamptuliconStrike";
	rename -uid "969A3972-C44E-E1F6-5C08-E08AD0F8A01E";
	setAttr ".bd" 0.056000001728534698;
createNode aiStandardSurface -n "StockKamptulicon";
	rename -uid "336A2094-0741-A171-46B6-6D94981D5208";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 8 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.079999998211860657;
	setAttr ".coat_roughness" 0.4699999988079071;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"crumb cork and caoutchouc\", \"family\": \"floor covering\", \"finish\": \"rolled and cut\", \"key\": \"Kamptulicon\", \"name\": \"Kamptulicon\", \"profile\": {\"chartCm\": [8.0, 8.0, 0.056], \"coat\": 0.08, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [7, 10, 0], \"palette\": [\"211c16\", \"503e30\", \"856848\", \"b1906a\"], \"repeat\": \"paired placements\", \"roughRange\": [0.47, 0.79], \"section\": \"floor\", \"sheen\": 0.02, \"technique\": \"crumb\"}, \"source\": \"Kamptulicon\", \"structure\": \"irregular cut cork islands compressed in resilient binder\"}";
createNode shadingEngine -n "StockKamptuliconSG";
	rename -uid "96AB94C3-2E42-E774-9B21-A791AF853846";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo6";
	rename -uid "EAF3B024-2144-2D19-5AA2-D898F5B79D0F";
createNode polyPlane -n "polyPlane6";
	rename -uid "6E23345B-7948-A6A2-D6C6-918C3CC793C6";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex19";
	rename -uid "654E3747-3741-0F5B-3CBF-F0B01624908B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.016 0 ;
	setAttr ".rs" 440932678;
createNode polyMoveVertex -n "polyMoveVertex20";
	rename -uid "B99606CF-5B42-6133-1417-918ABF940FF0";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.016 0 ;
	setAttr ".pvt" -type "float3" 0 -0.016000001 4 ;
	setAttr ".rs" 368002286;
createNode multiplyDivide -n "StockKamptuliconReading";
	rename -uid "246DC61C-684B-AAF0-75D1-918B83CE8980";
	setAttr ".i1" -type "float3" 0.62898338 0.79000002 1 ;
createNode fractal -n "StockLinoleumFormation";
	rename -uid "D4C4A1A0-1F4D-CCAF-0B22-2C889200D043";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockLinoleumFormationChart";
	rename -uid "679709C8-6246-E193-B5B3-2094A085F3B5";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 1.1080327 0.74715137 ;
createNode fractal -n "StockLinoleumStriation";
	rename -uid "11FB47AE-964A-FA77-5FFA-4CA07A2136DF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLinoleumStriationChart";
	rename -uid "9DE1D446-7541-3F91-20C7-41A8367C6525";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 20 ;
	setAttr ".of" -type "float2" 1.5546738 1.0483234 ;
createNode fractal -n "StockLinoleumFibreTips";
	rename -uid "A32A38D5-4B4D-4E88-23B3-6F99959D6A62";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLinoleumFibreTipsChart";
	rename -uid "A8D00327-1340-A533-C0E6-EE82FC5FA430";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 188 198 ;
	setAttr ".of" -type "float2" 2.0013146 1.3494954 ;
createNode fractal -n "StockLinoleumCrushedDust";
	rename -uid "DFF3838A-164E-E4A4-A1E8-45B7510FF830";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockLinoleumCrushedDustChart";
	rename -uid "804B3A6D-8849-4D89-18E9-B0B06BF75EA5";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 62 82 ;
	setAttr ".of" -type "float2" 2.4479558 1.6506674 ;
createNode ramp -n "StockLinoleumMineralEdges";
	rename -uid "F67A666B-9B4D-1CFF-8E3D-43BD68C5537B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockLinoleumFines";
	rename -uid "EFE62996-ED47-3B1A-C7AD-438DCA63626D";
createNode fractal -n "StockLinoleumCalender";
	rename -uid "A8C69633-594C-B5BE-2FDE-7FA9682A20BF";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockLinoleumCalenderChart";
	rename -uid "3D79EF37-A34C-EB1A-CD45-EF86859F2A8E";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 34 ;
	setAttr ".of" -type "float2" 2.8945968 1.9518393 ;
createNode ramp -n "StockLinoleumGranulate";
	rename -uid "6BA32521-9149-837E-2D8D-A6989F5BBF04";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.23999999463558197;
	setAttr ".cel[1].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[2].ep" 0.36000001430511475;
	setAttr ".cel[2].ec" -type "float3" 0.72000003 0.72000003 0.72000003 ;
	setAttr ".cel[3].ep" 0.68999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.88 0.88 0.88 ;
createNode blendColors -n "StockLinoleumMarbling";
	rename -uid "7430AE11-D242-1B2F-EC22-87819CD1CA97";
createNode plusMinusAverage -n "StockLinoleumDrawn";
	rename -uid "4417E1DE-454A-613B-366B-A0B4541ACD41";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockLinoleumDrawn0";
	rename -uid "D08D0B23-B447-388B-A993-139717B7D43F";
	setAttr ".i2" 0.42;
createNode multDL -n "StockLinoleumDrawn1";
	rename -uid "A355BDFE-3449-44FC-2421-2C8153313883";
	setAttr ".i2" 0.58;
createNode plusMinusAverage -n "StockLinoleumImpression";
	rename -uid "061B5C95-824A-B126-4C80-F492DFDE1227";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLinoleumImpression0";
	rename -uid "A6973878-1343-171B-F279-2AA0BC8098F3";
	setAttr ".i2" 0.7;
createNode multDL -n "StockLinoleumImpression1";
	rename -uid "0948DABA-0549-572D-3AC6-A9B155F7064B";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLinoleumImpression2";
	rename -uid "EFA1B5FE-A14B-61DA-1BBD-A8A7B12E5C85";
	setAttr ".i2" 0.1;
createNode multDL -n "StockLinoleumImpression3";
	rename -uid "BF8A5F28-CA42-A2CE-F8FB-629B66482977";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockLinoleumContact";
	rename -uid "B30AC3C9-D04D-0213-7EF3-5E8247149EE0";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLinoleumContact0";
	rename -uid "7BD9423E-FF4F-2031-1F0E-19BECE3237DD";
	setAttr ".i2" 0.66;
createNode multDL -n "StockLinoleumContact1";
	rename -uid "354F38A4-904A-7976-CE24-0FBF0F102C31";
	setAttr ".i2" 0.14;
createNode multDL -n "StockLinoleumContact2";
	rename -uid "3EC55943-9A48-D414-86D5-59B2E5AB848D";
	setAttr ".i2" 0.17;
createNode multDL -n "StockLinoleumContact3";
	rename -uid "8691897F-8944-A55C-6E26-45AB369D85F9";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockLinoleumSizing";
	rename -uid "17CE17B9-8949-7510-CAF7-19AA9B56570E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockLinoleumSizing0";
	rename -uid "83157DD7-F942-C70D-9A8B-2E95D3733239";
	setAttr ".i2" 0.56;
createNode multDL -n "StockLinoleumSizing1";
	rename -uid "BDC3D5F9-144B-442E-2160-3988BE6061FC";
	setAttr ".i2" 0.23;
createNode multDL -n "StockLinoleumSizing2";
	rename -uid "6A89841B-4D49-C99E-2C9A-539E850805B7";
	setAttr ".i2" 0.13;
createNode multDL -n "StockLinoleumSizing3";
	rename -uid "508A2169-0C44-DBF4-FAAD-7087AB3565E9";
	setAttr ".i2" 0.08;
createNode ramp -n "StockLinoleumPigment";
	rename -uid "E4879FD2-2843-F711-B028-48BEB31EEC17";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.045186203 0.015208514 0.0097212177 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.16513219 0.042311411 0.026241222 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.31854677 0.070360094 0.031896032 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.56471151 0.24620132 0.082282707 ;
createNode ramp -n "StockLinoleumScatter";
	rename -uid "01F350D8-5940-222D-1D5F-C69BAF6EE905";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.31 0.31 0.31 ;
createNode ramp -n "StockLinoleumSection";
	rename -uid "5FF982B9-F34A-0288-091F-10A361628D4B";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockLinoleumStrike";
	rename -uid "D872EF3C-EC4F-CCE1-C946-B1B0FCD8C256";
	setAttr ".bd" 0.028999999165534973;
createNode aiStandardSurface -n "StockLinoleum";
	rename -uid "782DD7AA-C84D-85CC-664D-DC9D64A01CA9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 11 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.25999999046325684;
	setAttr ".coat_roughness" 0.31000000238418579;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"oxidised linseed cement, cork dust, hessian\", \"family\": \"floor covering\", \"finish\": \"calendered face\", \"key\": \"Linoleum\", \"name\": \"Linoleum\", \"profile\": {\"chartCm\": [11.0, 9.0, 0.029], \"coat\": 0.26, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [4, 13, 0], \"palette\": [\"3c2119\", \"713a2d\", \"994b32\", \"c68851\"], \"repeat\": \"paired placements\", \"roughRange\": [0.31, 0.61], \"section\": \"floor\", \"sheen\": 0.02, \"technique\": \"streak\"}, \"source\": \"Linoleum\", \"structure\": \"layered and drawn cork granules with press lines\"}";
createNode shadingEngine -n "StockLinoleumSG";
	rename -uid "CA443659-3746-6781-782F-05B126F3663F";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo7";
	rename -uid "53DB2864-9F4D-9570-37AB-E39CEF2ACFF9";
createNode polyPlane -n "polyPlane7";
	rename -uid "C31C0F80-8A4E-7E5A-4ADF-5CB0D4D4A286";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex21";
	rename -uid "4F82EF85-1A41-4979-1170-F78230ED12C8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.018000000000000002 0 ;
	setAttr ".rs" 799947959;
createNode polyMoveVertex -n "polyMoveVertex22";
	rename -uid "48ADE08E-DD4E-6013-24FD-30896FB3A2DE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.018000000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 -0.017999999 4.5 ;
	setAttr ".rs" 2018011892;
createNode multiplyDivide -n "StockLinoleumReading";
	rename -uid "358BF2E8-0841-621A-BA70-3EB594700CD2";
	setAttr ".i1" -type "float3" 0.27696675 0.45838216 1 ;
createNode fractal -n "StockPulpReliefCeilingPaperFormation";
	rename -uid "8758DCAB-4643-0411-9519-7382B5739769";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPulpReliefCeilingPaperFormationChart";
	rename -uid "1C4BB82C-8C46-6350-7E5D-CE887AE746C1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 5.945641 4.009172 ;
createNode fractal -n "StockPulpReliefCeilingPaperStriation";
	rename -uid "E46DF0F0-0F45-A71E-185C-0AA745340B41";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPulpReliefCeilingPaperStriationChart";
	rename -uid "9F6F7252-AC4D-9553-DE2A-52980C0B0CED";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 6.392282 4.3103442 ;
createNode fractal -n "StockPulpReliefCeilingPaperFibreTips";
	rename -uid "DA678FCA-1543-997F-DBA5-BFABC52F7A17";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockPulpReliefCeilingPaperFibreTipsChart";
	rename -uid "8C4C24E1-6447-5EE5-6148-DD97EF0ACFB8";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 6.838923 4.611516 ;
createNode fractal -n "StockPulpReliefCeilingPaperFeltSide";
	rename -uid "F341EAFA-1245-8F4A-EB20-BDA56FA753B7";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockPulpReliefCeilingPaperFeltSideChart";
	rename -uid "27D301B9-9040-69DD-6638-A382B6950F2A";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 216 104 ;
	setAttr ".of" -type "float2" 7.2855639 4.9126878 ;
createNode ramp -n "StockPulpReliefCeilingPaperFibreEnds";
	rename -uid "6C185048-3C41-514F-B8BB-F1B6E4F7D720";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperShortFibre";
	rename -uid "558CE9C6-C34B-535F-7E4C-DBACB7AF40C4";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperShortFibre0";
	rename -uid "E6FA0347-6E42-FD7C-F101-C880709FADC9";
	setAttr ".i2" 0.51;
createNode multDL -n "StockPulpReliefCeilingPaperShortFibre1";
	rename -uid "0A0DB60C-454D-CCAF-FC86-A98D3686F247";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPulpReliefCeilingPaperShortFibre2";
	rename -uid "2EFF938D-9C46-2A30-E5A6-A1822FD2ADAE";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockPulpReliefCeilingPaperOutlineSpacing";
	rename -uid "3EE7FC5E-8148-212E-8283-06BD0E89032F";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperOutline";
	rename -uid "B60881A3-804E-365E-E251-CC98DED16DBB";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperButtonSpacing";
	rename -uid "EE134DB0-0446-0DF5-C14F-B4A015F73A91";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperButton";
	rename -uid "E25A71A2-D046-D610-263C-D7959E4B3948";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperPetalSpacing";
	rename -uid "0B04A554-DB4F-257C-4AD5-2BB2427D24A7";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.19599999 0 ;
createNode ramp -n "StockPulpReliefCeilingPaperPetal";
	rename -uid "AC5871C1-4147-C05A-958B-4F82F4FDFEC1";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperBudSpacing";
	rename -uid "7025D833-264A-BE32-F70E-68B78C558A90";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.19599999 0 ;
createNode ramp -n "StockPulpReliefCeilingPaperBud";
	rename -uid "82DF251A-9C48-004E-4FF8-34A5F5A2A727";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperLeaves";
	rename -uid "742C9E7C-B341-24A1-D40B-109BCB326D4C";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperLeaves0";
	rename -uid "C2EC8862-0F4F-14F7-C275-6D8ED27CF458";
	setAttr ".i2" 0.5;
createNode multDL -n "StockPulpReliefCeilingPaperLeaves1";
	rename -uid "941B3C49-2D4F-2EA7-3BDF-64AEBFFC2A07";
	setAttr ".i2" 0.5;
createNode place2dTexture -n "StockPulpReliefCeilingPaperReedSpacing";
	rename -uid "61BCCB02-6B4E-9EE9-7D38-E98810E3FBEC";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperReed";
	rename -uid "8A5CB991-AC4B-73C0-8CF7-D39245096BF7";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockPulpReliefCeilingPaperMouldSpacing";
	rename -uid "9F9858CC-C645-78B8-F182-3F9452DC2F17";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockPulpReliefCeilingPaperMould";
	rename -uid "2C0BC124-2749-9390-555E-AE984BA78E6E";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.31999999284744263;
	setAttr ".cel[1].ec" -type "float3" 0.73000002 0.73000002 0.73000002 ;
	setAttr ".cel[2].ep" 0.41999998688697815;
	setAttr ".cel[2].ec" -type "float3" 0.19 0.19 0.19 ;
	setAttr ".cel[3].ep" 0.56999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[4].ep" 0.99000000953674316;
	setAttr ".cel[4].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperCarving";
	rename -uid "8979597D-D247-EE31-214F-BD97FEADF4BE";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperCarving0";
	rename -uid "045DB361-6840-3351-1AF1-B3BFCD9AAB94";
	setAttr ".i2" 0.35;
createNode multDL -n "StockPulpReliefCeilingPaperCarving1";
	rename -uid "E889CE6A-F747-9BA4-FE4B-388874E89012";
	setAttr ".i2" 0.32;
createNode multDL -n "StockPulpReliefCeilingPaperCarving2";
	rename -uid "8454CCE5-7541-9FDA-BE5E-4395B15F83D3";
	setAttr ".i2" 0.33;
createNode blendColors -n "StockPulpReliefCeilingPaperPressing";
	rename -uid "6079DDFE-3448-4178-EBF9-C596C8AE9CB3";
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperImpression";
	rename -uid "1EFAEB10-6D41-C8AB-B90D-10BEB72A2486";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperImpression0";
	rename -uid "37861D27-BC4B-DC5F-00FC-73A7D51653F3";
	setAttr ".i2" 0.7;
createNode multDL -n "StockPulpReliefCeilingPaperImpression1";
	rename -uid "70952628-F64D-923D-31F8-E8A36C3123C6";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPulpReliefCeilingPaperImpression2";
	rename -uid "355AC6D9-154F-1F0B-94FC-B4B2C76DA9E6";
	setAttr ".i2" 0.1;
createNode multDL -n "StockPulpReliefCeilingPaperImpression3";
	rename -uid "F399E4A5-AF43-E732-1AD9-4DAD6DBA578F";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperContact";
	rename -uid "642897C8-4045-AA6D-DAB0-2EB25A776E48";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperContact0";
	rename -uid "A14DA5BC-F149-2F0A-5F56-978F71234BFC";
	setAttr ".i2" 0.66;
createNode multDL -n "StockPulpReliefCeilingPaperContact1";
	rename -uid "0A98902A-2A40-D56A-18BA-ABB2DC809DC6";
	setAttr ".i2" 0.14;
createNode multDL -n "StockPulpReliefCeilingPaperContact2";
	rename -uid "957F56F7-714C-D234-6780-C6BC9B112BB7";
	setAttr ".i2" 0.17;
createNode multDL -n "StockPulpReliefCeilingPaperContact3";
	rename -uid "1724A708-284E-F08F-30EB-55A413466FA8";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockPulpReliefCeilingPaperSizing";
	rename -uid "1B18377D-A442-B99E-C34E-62A2719F9807";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockPulpReliefCeilingPaperSizing0";
	rename -uid "2A65AE86-144D-5204-708A-948DF6B4D060";
	setAttr ".i2" 0.56;
createNode multDL -n "StockPulpReliefCeilingPaperSizing1";
	rename -uid "2F9C06B4-BD40-569F-DCA3-E2B1DF589FC6";
	setAttr ".i2" 0.23;
createNode multDL -n "StockPulpReliefCeilingPaperSizing2";
	rename -uid "45078F11-0D41-B458-AFFD-AAA557F82478";
	setAttr ".i2" 0.13;
createNode multDL -n "StockPulpReliefCeilingPaperSizing3";
	rename -uid "DE83F28B-C745-0126-37A9-93BBC5B7B172";
	setAttr ".i2" 0.08;
createNode ramp -n "StockPulpReliefCeilingPaperPigment";
	rename -uid "0894694D-BC4E-6992-1044-3EB74EBA46BE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.17144111 0.13843161 0.093058966 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.38642943 0.33716363 0.25015828 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.65837485 0.59061885 0.47353148 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.838799 0.78353781 0.63759685 ;
createNode ramp -n "StockPulpReliefCeilingPaperScatter";
	rename -uid "97964C19-014B-61D9-1CC4-9BACFC89CEA3";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.67000002 0.67000002 0.67000002 ;
createNode ramp -n "StockPulpReliefCeilingPaperSection";
	rename -uid "64C46226-1F4C-8EB1-1620-3BB207179F15";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockPulpReliefCeilingPaperStrike";
	rename -uid "021F2331-104D-D3AC-499A-B38448B1AB8D";
	setAttr ".bd" 0.14499999582767487;
createNode aiStandardSurface -n "StockPulpReliefCeilingPaper";
	rename -uid "A96E5835-6D42-E36F-193A-9CB7AC0A42DD";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 16 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.67000001668930054;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cotton pulp, chalk and size\", \"family\": \"wall covering\", \"finish\": \"distemper white\", \"key\": \"PulpReliefCeilingPaper\", \"name\": \"Pulp relief ceiling paper\", \"profile\": {\"chartCm\": [16.0, 16.0, 0.145], \"coat\": 0.02, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [2, 2, 0], \"palette\": [\"736856\", \"a79d89\", \"d4cab7\", \"ece5d1\"], \"repeat\": \"paired placements\", \"roughRange\": [0.67, 0.93], \"section\": \"panel\", \"sheen\": 0.02, \"technique\": \"star\"}, \"source\": \"\", \"structure\": \"recessed star and fluted button in pressed pulp\"}";
createNode shadingEngine -n "StockPulpReliefCeilingPaperSG";
	rename -uid "792DDCB9-6041-4E37-BF18-83A88F4D929B";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo8";
	rename -uid "895E99BC-C94B-A4E3-E66B-B58303B89EE0";
createNode polyPlane -n "polyPlane8";
	rename -uid "9EB69595-DC40-B414-915A-A4B3E645A2E6";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex23";
	rename -uid "4908B13D-9746-4076-615C-27BA7582B138";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.352 0 ;
	setAttr ".rs" 2072033300;
createNode polyMoveVertex -n "polyMoveVertex24";
	rename -uid "47926F6D-8B4F-A827-E593-1199690DE5F6";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.144 0 ;
	setAttr ".pvt" -type "float3" 0 -0.352 8 ;
	setAttr ".rs" 547550377;
createNode polyMoveVertex -n "polyMoveVertex25";
	rename -uid "A299E400-924A-672C-45DA-F684E9B2056C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.032 0 ;
	setAttr ".pvt" -type "float3" 0 -0.14399999 6.6666665 ;
	setAttr ".rs" 151009409;
createNode polyMoveVertex -n "polyMoveVertex26";
	rename -uid "FF624153-4F4B-3076-49BA-089FB509EDC8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.08 0 ;
	setAttr ".pvt" -type "float3" 0 0.032000002 -6.666667 ;
	setAttr ".rs" 265994704;
createNode multiplyDivide -n "StockPulpReliefCeilingPaperReading";
	rename -uid "FD31DF45-F14F-9164-E798-13BA97B337A3";
	setAttr ".i1" -type "float3" 0.045415584 0.92620856 1 ;
createNode fractal -n "StockImitationGiltLeatherHangingFormation";
	rename -uid "478B8D26-E141-859E-2C05-96ADE08EBE43";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockImitationGiltLeatherHangingFormationChart";
	rename -uid "299A2977-0A4C-FD3B-8033-C9A9DDE55EFE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 5.5110121 3.7160997 ;
createNode fractal -n "StockImitationGiltLeatherHangingStriation";
	rename -uid "D49BF7E5-904F-CFDA-252E-D4A6C3A676E6";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockImitationGiltLeatherHangingStriationChart";
	rename -uid "A54C60C8-794C-6C17-3B39-2AB39EC2C848";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 4 ;
	setAttr ".of" -type "float2" 5.957653 4.017272 ;
createNode fractal -n "StockImitationGiltLeatherHangingFibreTips";
	rename -uid "0202036C-5446-A53F-BE7F-9CB49AF68EC4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockImitationGiltLeatherHangingFibreTipsChart";
	rename -uid "F7A60AAD-0E4B-2717-4D01-EC950A5F72F1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 6.404294 4.3184438 ;
createNode fractal -n "StockImitationGiltLeatherHangingCrushedDust";
	rename -uid "57869F65-EB4B-E36D-CEC6-E68675F619D4";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockImitationGiltLeatherHangingCrushedDustChart";
	rename -uid "D5F5050F-EB4B-9547-FBD0-4E9C2C2E764C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 6.850935 4.619616 ;
createNode ramp -n "StockImitationGiltLeatherHangingMineralEdges";
	rename -uid "C2468AF5-894A-7D28-3CC5-119FA295D1AA";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockImitationGiltLeatherHangingFines";
	rename -uid "B9B1F4F7-7745-8F7A-D2D6-CAA0D61CDE9C";
createNode place2dTexture -n "StockImitationGiltLeatherHangingOutlineSpacing";
	rename -uid "4990E03C-684A-5CA0-8F27-AB844D2A4304";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockImitationGiltLeatherHangingOutline";
	rename -uid "2AB68E99-1744-6107-074C-B88327969178";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingButtonSpacing";
	rename -uid "2D02FAFD-5542-3214-55B8-F08C44F10673";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockImitationGiltLeatherHangingButton";
	rename -uid "D5DFD31E-4347-AC45-3A3C-A3918823E2F8";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingPetalSpacing";
	rename -uid "BCA5E08D-5246-02F7-E2E0-FC95BC98F78E";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.19599999 0 ;
createNode ramp -n "StockImitationGiltLeatherHangingPetal";
	rename -uid "6856919B-D544-4167-6C3E-6DA510B337FF";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingBudSpacing";
	rename -uid "99C20B48-574D-8732-A777-8B844AAD934E";
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" -0.19599999 0 ;
createNode ramp -n "StockImitationGiltLeatherHangingBud";
	rename -uid "B8EB2306-D14F-EDC4-610B-81B3428CDEC8";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.93000001 0.93000001 0.93000001 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.38999998569488525;
	setAttr ".cel[3].ec" -type "float3" 0.25999999 0.25999999 0.25999999 ;
	setAttr ".cel[4].ep" 0.46000000834465027;
	setAttr ".cel[4].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.061999999 0.061999999 0.061999999 ;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingLeaves";
	rename -uid "C832781A-BC4A-43A9-8E0B-1D9417BEB93B";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingLeaves0";
	rename -uid "1D280CF0-054C-A4C6-21F5-DDB555664484";
	setAttr ".i2" 0.5;
createNode multDL -n "StockImitationGiltLeatherHangingLeaves1";
	rename -uid "9BA44AD6-F444-9316-CFEF-73B2FA5BE307";
	setAttr ".i2" 0.5;
createNode place2dTexture -n "StockImitationGiltLeatherHangingReedSpacing";
	rename -uid "7341ECAF-544D-D910-3F34-CAA83B8FDB44";
	setAttr ".re" -type "float2" 2 2 ;
createNode ramp -n "StockImitationGiltLeatherHangingReed";
	rename -uid "64859DE7-A248-B0AE-CC23-FBBB2C716BBC";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockImitationGiltLeatherHangingChainSpacing";
	rename -uid "B6286606-3D49-8681-A0A9-F98DEC49D40F";
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockImitationGiltLeatherHangingChain";
	rename -uid "E4060291-4A47-CC60-74A4-FCA5864AADF7";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.10499999672174454;
	setAttr ".cel[1].ec" -type "float3" 0.31999999 0.31999999 0.31999999 ;
	setAttr ".cel[2].ep" 0.14000000059604645;
	setAttr ".cel[2].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.46000001 0.46000001 0.46000001 ;
	setAttr ".cel[4].ep" 0.34000000357627869;
	setAttr ".cel[4].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[5].ep" 0.37400001287460327;
	setAttr ".cel[5].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[6].ep" 0.42500001192092896;
	setAttr ".cel[6].ec" -type "float3" 0.75 0.75 0.75 ;
	setAttr ".cel[7].ep" 0.49000000953674316;
	setAttr ".cel[7].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[8].ep" 0.99000000953674316;
	setAttr ".cel[8].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingGiltBand";
	rename -uid "343132F9-8A47-C5E7-29EF-03B65EBFBC39";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingGiltBand0";
	rename -uid "53F7FB05-A643-49D0-D3FE-B8A063AADFFE";
	setAttr ".i2" 0.42;
createNode multDL -n "StockImitationGiltLeatherHangingGiltBand1";
	rename -uid "10E6FDA2-3A49-8C16-E109-E8A33ACFCF46";
	setAttr ".i2" 0.32;
createNode multDL -n "StockImitationGiltLeatherHangingGiltBand2";
	rename -uid "173A6150-7743-A3FD-639E-60AC61273540";
	setAttr ".i2" 0.18;
createNode multDL -n "StockImitationGiltLeatherHangingGiltBand3";
	rename -uid "2F95D191-4044-9577-997D-589E30F175F6";
	setAttr ".i2" 0.08;
createNode ramp -n "StockImitationGiltLeatherHangingStamp";
	rename -uid "F89212C3-474F-7B37-51B3-43A30C216FFB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.15000000596046448;
	setAttr ".cel[0].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[1].ep" 0.37000000476837158;
	setAttr ".cel[1].ec" -type "float3" 0.34 0.34 0.34 ;
	setAttr ".cel[2].ep" 0.43000000715255737;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.56999999284744263;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
createNode blendColors -n "StockImitationGiltLeatherHangingBronze";
	rename -uid "73ABA6C8-7246-BA81-9D0C-5F92045EA328";
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingImpression";
	rename -uid "077E0F18-EA47-1221-B04E-51825C432172";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingImpression0";
	rename -uid "39F9BF9F-8C4D-D49A-72F7-F8B33FCADB2B";
	setAttr ".i2" 0.7;
createNode multDL -n "StockImitationGiltLeatherHangingImpression1";
	rename -uid "28D58021-1740-9440-3C30-69A97F004630";
	setAttr ".i2" 0.14;
createNode multDL -n "StockImitationGiltLeatherHangingImpression2";
	rename -uid "75F05B5B-DA4C-9027-9505-47898893F898";
	setAttr ".i2" 0.1;
createNode multDL -n "StockImitationGiltLeatherHangingImpression3";
	rename -uid "8BF3CDE5-344F-9785-ED75-F48B91957B7E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingContact";
	rename -uid "6038C241-FE46-35E2-1FE3-5BB09BFF5FA5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingContact0";
	rename -uid "7EEB46FC-4C47-E727-2815-C5989DBC406C";
	setAttr ".i2" 0.66;
createNode multDL -n "StockImitationGiltLeatherHangingContact1";
	rename -uid "3A2F4FF1-2848-0BF0-0CD9-5A9DAB7C3C13";
	setAttr ".i2" 0.14;
createNode multDL -n "StockImitationGiltLeatherHangingContact2";
	rename -uid "C8BBAB94-F14B-1B4B-A38D-61B8CC011064";
	setAttr ".i2" 0.17;
createNode multDL -n "StockImitationGiltLeatherHangingContact3";
	rename -uid "801DA4C1-4248-777E-1745-8CA298AE8DD5";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockImitationGiltLeatherHangingSizing";
	rename -uid "FC899E74-D141-D482-1B13-E9B4B32DDD59";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockImitationGiltLeatherHangingSizing0";
	rename -uid "ADA27B88-804C-4E68-1CCC-30956DA0499E";
	setAttr ".i2" 0.56;
createNode multDL -n "StockImitationGiltLeatherHangingSizing1";
	rename -uid "4AB7BACF-244B-59ED-227C-4A9070576B40";
	setAttr ".i2" 0.23;
createNode multDL -n "StockImitationGiltLeatherHangingSizing2";
	rename -uid "1100ADAB-DB4B-C7BE-EBB2-AF81D7E114BC";
	setAttr ".i2" 0.13;
createNode multDL -n "StockImitationGiltLeatherHangingSizing3";
	rename -uid "42E983FF-A04C-6EC3-88D5-CBA427DAFC15";
	setAttr ".i2" 0.08;
createNode ramp -n "StockImitationGiltLeatherHangingPigment";
	rename -uid "E7823585-4E43-91D5-A48C-5298D43A7FA6";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.038204372 0.016807375 0.0091340588 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.13843161 0.056128491 0.023153367 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.45078579 0.22696587 0.059511237 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.68668532 0.41788507 0.14126329 ;
createNode ramp -n "StockImitationGiltLeatherHangingScatter";
	rename -uid "D489415C-1B47-0EB5-54B1-E181451AB80F";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.42500001 0.42500001 0.42500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.25 0.25 0.25 ;
createNode ramp -n "StockImitationGiltLeatherHangingSection";
	rename -uid "64A4B37B-1E43-F40C-FF32-91ADA875A329";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockImitationGiltLeatherHangingStrike";
	rename -uid "BD85DD32-E94E-2E90-9DC0-29BBDBABE76E";
	setAttr ".bd" 0.11500000208616257;
createNode aiStandardSurface -n "StockImitationGiltLeatherHanging";
	rename -uid "8ED12119-044A-E33C-7BC4-159DC36FD9F9";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 18 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 25 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.039999999105930328;
	setAttr ".sheen_roughness" 0.43200001120567322;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.50999999046325684;
	setAttr ".coat_roughness" 0.25;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"embossed paper, varnish and bronze powder\", \"family\": \"wall covering\", \"finish\": \"bronze varnish\", \"key\": \"ImitationGiltLeatherHanging\", \"name\": \"Imitation gilt leather hanging\", \"profile\": {\"chartCm\": [18.0, 25.0, 0.115], \"coat\": 0.51, \"coverage\": 1.0, \"detail\": \"foil\", \"formation\": [2, 2, 0], \"palette\": [\"372318\", \"68432a\", \"b38345\", \"d8ad69\"], \"repeat\": \"paired placements\", \"roughRange\": [0.25, 0.6], \"section\": \"panel\", \"sheen\": 0.04, \"technique\": \"ogee\"}, \"source\": \"\", \"structure\": \"linked ogee ribs and beaded intersection\"}";
createNode shadingEngine -n "StockImitationGiltLeatherHangingSG";
	rename -uid "577CA6F8-E64D-765B-241A-D4937652D08A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo9";
	rename -uid "711C9791-D44D-3C51-5AFD-6983F20EB2A7";
createNode polyPlane -n "polyPlane9";
	rename -uid "E9D53FC7-E44D-FB41-25A3-21BC294372E3";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex27";
	rename -uid "E01C3843-5246-0AE1-2AEC-2DBD9B13C9EB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.54999999999999993 0 ;
	setAttr ".rs" 1130335952;
createNode polyMoveVertex -n "polyMoveVertex28";
	rename -uid "ECCD5016-C242-CEF5-D013-1DACD108E35A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.22499999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.55000001 12.5 ;
	setAttr ".rs" 343743975;
createNode polyMoveVertex -n "polyMoveVertex29";
	rename -uid "5DED8D02-DC43-D6E5-CB7F-F1AE15750501";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.05 0 ;
	setAttr ".pvt" -type "float3" 0 -0.22499999 10.416667 ;
	setAttr ".rs" 1111801318;
createNode polyMoveVertex -n "polyMoveVertex30";
	rename -uid "211BBD2A-4549-2D7F-99F2-4B8F85F1F97C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.125 0 ;
	setAttr ".pvt" -type "float3" 0 0.050000001 -10.416666 ;
	setAttr ".rs" 225850724;
createNode multiplyDivide -n "StockImitationGiltLeatherHangingReading";
	rename -uid "437DCEE9-7E4D-33CC-D439-CEA968E06269";
	setAttr ".i1" -type "float3" 0.25663954 0.56747645 1 ;
createNode fractal -n "StockWoodgrainPaperHangingFormation";
	rename -uid "34E8AC64-4F45-F8F4-58A0-96B57B3C0352";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockWoodgrainPaperHangingFormationChart";
	rename -uid "82F64C42-4740-111D-E9CB-CB95DB5CAD4B";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 4.3457026 2.9303267 ;
createNode fractal -n "StockWoodgrainPaperHangingStriation";
	rename -uid "C896FAAC-BA4D-1269-7DB8-009F1766A5F8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWoodgrainPaperHangingStriationChart";
	rename -uid "9C933EA3-B04B-D039-DB24-2BB188854433";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 20 6 ;
	setAttr ".of" -type "float2" 4.7923441 3.2314987 ;
createNode fractal -n "StockWoodgrainPaperHangingFibreTips";
	rename -uid "85EC7541-214B-2E12-58A0-488137EDEEA8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWoodgrainPaperHangingFibreTipsChart";
	rename -uid "C03CB0D7-2C48-292A-FC07-88B4FA88DC81";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 5.2389851 3.5326707 ;
createNode fractal -n "StockWoodgrainPaperHangingFeltSide";
	rename -uid "753C52ED-C34D-3B33-018F-C2ADF6F9675E";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockWoodgrainPaperHangingFeltSideChart";
	rename -uid "3438FD27-A246-E1B9-7CDB-39B59ABFAC63";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 216 104 ;
	setAttr ".of" -type "float2" 5.685626 3.8338428 ;
createNode ramp -n "StockWoodgrainPaperHangingFibreEnds";
	rename -uid "FC9B9738-2144-C2D1-0666-E0824CB69F1E";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.2199999988079071;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.47999998927116394;
	setAttr ".cel[1].ec" -type "float3" 0.38999999 0.38999999 0.38999999 ;
	setAttr ".cel[2].ep" 0.56000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[3].ep" 0.72000002861022949;
	setAttr ".cel[3].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingShortFibre";
	rename -uid "1B2D4088-FA45-B7FE-8A55-F982C1C7EE56";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingShortFibre0";
	rename -uid "F2766AA4-2C4F-AC1B-7559-C396F6289CBF";
	setAttr ".i2" 0.51;
createNode multDL -n "StockWoodgrainPaperHangingShortFibre1";
	rename -uid "A5ADCD9E-C840-9019-C049-79B2AB5DC85B";
	setAttr ".i2" 0.32;
createNode multDL -n "StockWoodgrainPaperHangingShortFibre2";
	rename -uid "5C66A07C-514A-F0A9-85F7-A293EBC36451";
	setAttr ".i2" 0.17;
createNode place2dTexture -n "StockWoodgrainPaperHangingGroundSpacing";
	rename -uid "DBC730E6-B943-6D6E-D26E-1EB3FAE7C0A4";
	setAttr ".re" -type "float2" 14 1 ;
createNode ramp -n "StockWoodgrainPaperHangingGround";
	rename -uid "43A4AF0C-A044-1F75-E9D2-0D8A3E20BCB4";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
	setAttr ".cel[1].ep" 0.05000000074505806;
	setAttr ".cel[1].ec" -type "float3" 0.18000001 0.18000001 0.18000001 ;
	setAttr ".cel[2].ep" 0.37999999523162842;
	setAttr ".cel[2].ec" -type "float3" 0.38 0.38 0.38 ;
	setAttr ".cel[3].ep" 0.76999998092651367;
	setAttr ".cel[3].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[4].ep" 0.9100000262260437;
	setAttr ".cel[4].ec" -type "float3" 0.95999998 0.95999998 0.95999998 ;
	setAttr ".cel[5].ep" 0.97699999809265137;
	setAttr ".cel[5].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.064000003 0.064000003 0.064000003 ;
createNode fractal -n "StockWoodgrainPaperHangingRays";
	rename -uid "C0D6541E-4A4C-5F7C-5D1E-34AA2204F789";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockWoodgrainPaperHangingRaysChart";
	rename -uid "60D401D7-EE44-932F-2FB8-D28EE5F0E2C9";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 28 4 ;
	setAttr ".of" -type "float2" 6.132267 4.1350145 ;
createNode ramp -n "StockWoodgrainPaperHangingPrintedRay";
	rename -uid "4AF27FC7-E247-B3E9-5F75-D19A12AC1E8B";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.41 0.41 0.41 ;
	setAttr ".cel[2].ep" 0.2199999988079071;
	setAttr ".cel[2].ec" -type "float3" 0.17 0.17 0.17 ;
	setAttr ".cel[3].ep" 0.34000000357627869;
	setAttr ".cel[3].ec" -type "float3" 0.76999998 0.76999998 0.76999998 ;
	setAttr ".cel[4].ep" 0.57999998331069946;
	setAttr ".cel[4].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
createNode blendColors -n "StockWoodgrainPaperHangingComb";
	rename -uid "F0D4D10E-AF48-1C36-EB60-5684F6BAC046";
createNode plusMinusAverage -n "StockWoodgrainPaperHangingRoller";
	rename -uid "11EC0572-DE43-719C-4DE4-54892D7524BA";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingRoller0";
	rename -uid "7ACD414F-804A-D467-CAD7-92956CB23C92";
	setAttr ".i2" 0.7;
createNode multDL -n "StockWoodgrainPaperHangingRoller1";
	rename -uid "6E8D4D31-E04F-5972-43AD-D6AD2173FD12";
	setAttr ".i2" 0.3;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingImpression";
	rename -uid "5C712F55-1F41-C130-CC14-868B0478664D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingImpression0";
	rename -uid "2103F694-F04C-5814-631F-308747BA2CE2";
	setAttr ".i2" 0.7;
createNode multDL -n "StockWoodgrainPaperHangingImpression1";
	rename -uid "E373E457-7B41-EA08-5DEA-81A7F0EE05F9";
	setAttr ".i2" 0.14;
createNode multDL -n "StockWoodgrainPaperHangingImpression2";
	rename -uid "9876B14C-6A43-E159-029D-94AC4948F8D8";
	setAttr ".i2" 0.1;
createNode multDL -n "StockWoodgrainPaperHangingImpression3";
	rename -uid "7B972908-0442-7CD7-B771-FF844644D4ED";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingContact";
	rename -uid "D7A1C2BD-9046-6A64-4C76-B6841F682EEE";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingContact0";
	rename -uid "79403C49-D84E-C488-B227-9BB7F64271C3";
	setAttr ".i2" 0.66;
createNode multDL -n "StockWoodgrainPaperHangingContact1";
	rename -uid "E8A71F4D-B546-FA1F-E3EF-11A63893C977";
	setAttr ".i2" 0.14;
createNode multDL -n "StockWoodgrainPaperHangingContact2";
	rename -uid "BBADD1A6-F848-6665-1854-AD9F987D8A84";
	setAttr ".i2" 0.17;
createNode multDL -n "StockWoodgrainPaperHangingContact3";
	rename -uid "9A3312DE-8A42-A7C9-E623-D781F80B1E62";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockWoodgrainPaperHangingSizing";
	rename -uid "AD77BBB5-E741-221A-F20B-19BFC4CA84D3";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockWoodgrainPaperHangingSizing0";
	rename -uid "28EAC31B-0146-59D6-1D88-67B43EA9290E";
	setAttr ".i2" 0.56;
createNode multDL -n "StockWoodgrainPaperHangingSizing1";
	rename -uid "CDDE43AB-7C4C-8978-B8DF-3CB8A8F67A31";
	setAttr ".i2" 0.23;
createNode multDL -n "StockWoodgrainPaperHangingSizing2";
	rename -uid "C2E3A051-3341-E625-4FF6-BCAA0B0A8169";
	setAttr ".i2" 0.13;
createNode multDL -n "StockWoodgrainPaperHangingSizing3";
	rename -uid "2134DDF0-0647-2ADB-2798-3BA6C5D61C6E";
	setAttr ".i2" 0.08;
createNode ramp -n "StockWoodgrainPaperHangingPigment";
	rename -uid "3C40A6DE-F944-0907-695F-DA9441E296D7";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.031896032 0.013702083 0.0069954102 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.18447499 0.072271854 0.024157632 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.35640013 0.16513219 0.072271854 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.61049557 0.31398872 0.10702311 ;
createNode ramp -n "StockWoodgrainPaperHangingScatter";
	rename -uid "0C44A36F-654D-7D28-3AFF-D79C00D5F06B";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.68000001 0.68000001 0.68000001 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.55000001 0.55000001 0.55000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.41999999 0.41999999 0.41999999 ;
createNode ramp -n "StockWoodgrainPaperHangingSection";
	rename -uid "0A92FA9A-4242-986A-3A5F-47910DBCBE36";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockWoodgrainPaperHangingStrike";
	rename -uid "A242E967-6340-D986-584D-BE8E45D89DA8";
	setAttr ".bd" 0.008999999612569809;
createNode aiStandardSurface -n "StockWoodgrainPaperHanging";
	rename -uid "A89B48D2-B249-73B1-84AD-87AACCF8F9F2";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 25 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 32 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.14000000059604645;
	setAttr ".coat_roughness" 0.41999998688697815;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"wood pulp, distemper and printed glaze\", \"family\": \"wall covering\", \"finish\": \"roller colour\", \"key\": \"WoodgrainPaperHanging\", \"name\": \"Woodgrain paper hanging\", \"profile\": {\"chartCm\": [25.0, 32.0, 0.009], \"coat\": 0.14, \"coverage\": 1.0, \"detail\": \"paper\", \"formation\": [14, 4, 0], \"palette\": [\"321f14\", \"774c2b\", \"a1714c\", \"cd985c\"], \"repeat\": \"paired placements\", \"roughRange\": [0.42, 0.68], \"section\": \"panel\", \"sheen\": 0.02, \"technique\": \"comb\"}, \"source\": \"\", \"structure\": \"combed imitation quartered oak in vertical bands\"}";
createNode shadingEngine -n "StockWoodgrainPaperHangingSG";
	rename -uid "6EB11AB5-E247-46F5-A365-A19489A38E1A";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo10";
	rename -uid "D152B11D-474B-692B-EEA0-F2840B0AAEFB";
createNode polyPlane -n "polyPlane10";
	rename -uid "2788AB8C-9D4B-22B8-3986-8294E1E4EBDA";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex31";
	rename -uid "A2DFB88C-FC46-EE71-2929-89B73FD86D60";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.704 0 ;
	setAttr ".rs" 1807238274;
createNode polyMoveVertex -n "polyMoveVertex32";
	rename -uid "6EE2AE98-0C42-B52F-0B43-5897E51FF6E8";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.288 0 ;
	setAttr ".pvt" -type "float3" 0 -0.704 16 ;
	setAttr ".rs" 791514199;
createNode polyMoveVertex -n "polyMoveVertex33";
	rename -uid "A2EE126E-D94A-1405-7778-96BF72BB79E3";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.064 0 ;
	setAttr ".pvt" -type "float3" 0 -0.28799999 13.333333 ;
	setAttr ".rs" 910330894;
createNode polyMoveVertex -n "polyMoveVertex34";
	rename -uid "040EDEEE-C249-AE58-DB57-2A95AFFE32B1";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.16 0 ;
	setAttr ".pvt" -type "float3" 0 0.064000003 -13.333334 ;
	setAttr ".rs" 702681275;
createNode multiplyDivide -n "StockWoodgrainPaperHangingReading";
	rename -uid "290E9994-E542-90D4-3D01-5BB31D474FC0";
	setAttr ".i1" -type "float3" 0.50129837 0.66500831 1 ;
createNode fractal -n "StockInlaidCorkFloorCoveringFormation";
	rename -uid "775E7681-3945-7553-81BE-9E9D92A99F6C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringFormationChart";
	rename -uid "C19A1541-9A43-3E2F-B795-B19A64A09E28";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.0087852 1.3545328 ;
createNode fractal -n "StockInlaidCorkFloorCoveringStriation";
	rename -uid "9643C997-FC42-460E-27BF-4BA4ECD5F0C8";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringStriationChart";
	rename -uid "B49B2476-D647-0A08-E701-918E690130F6";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 6 ;
	setAttr ".of" -type "float2" 2.4554262 1.6557049 ;
createNode fractal -n "StockInlaidCorkFloorCoveringFibreTips";
	rename -uid "AF00ECE1-D34A-1869-7B54-AD9358416272";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringFibreTipsChart";
	rename -uid "F06F635D-5449-C702-4F75-C5B05F0466E1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 318 318 ;
	setAttr ".of" -type "float2" 2.9020674 1.9568769 ;
createNode fractal -n "StockInlaidCorkFloorCoveringCrushedDust";
	rename -uid "1B8D9F51-B14D-EAB7-8F8C-5789E0469906";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringCrushedDustChart";
	rename -uid "CE401AA7-DC46-8A07-0554-F089834315E2";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 104 130 ;
	setAttr ".of" -type "float2" 3.3487084 2.2580488 ;
createNode ramp -n "StockInlaidCorkFloorCoveringMineralEdges";
	rename -uid "F683F74B-084A-A423-9A74-E4948C9C760F";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.089000001549720764;
	setAttr ".cel[0].ec" -type "float3" 0.039999999 0.039999999 0.039999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[3].ep" 0.67000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
createNode blendColors -n "StockInlaidCorkFloorCoveringFines";
	rename -uid "CC79C3DF-0F4F-5E13-D200-4CA23BE397E6";
createNode place2dTexture -n "StockInlaidCorkFloorCoveringMosaicSpacing";
	rename -uid "A8F7B118-574A-93FB-C37F-68B043B2DF32";
	setAttr ".re" -type "float2" 4 4 ;
createNode ramp -n "StockInlaidCorkFloorCoveringMosaic";
	rename -uid "4C95DD04-F040-3BCA-346B-B5B9A04460A8";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringToolSpacing";
	rename -uid "7BE5277B-D94A-8185-4E86-9A929A51460C";
	setAttr ".re" -type "float2" 4 4 ;
createNode ramp -n "StockInlaidCorkFloorCoveringTool";
	rename -uid "3BF6399A-CD4F-0D6A-2D8B-6B8EE36A59C4";
	setAttr ".t" 5;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.11 0.11 0.11 ;
	setAttr ".cel[1].ep" 0.2800000011920929;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.41999998688697815;
	setAttr ".cel[3].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[4].ep" 0.44999998807907104;
	setAttr ".cel[4].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockInlaidCorkFloorCoveringInsertSpacing";
	rename -uid "17E6F01E-9F4C-C6CB-AD12-4A90D7CDED94";
	setAttr ".re" -type "float2" 4 4 ;
	setAttr ".of" -type "float2" 0.5 0.5 ;
createNode ramp -n "StockInlaidCorkFloorCoveringInsert";
	rename -uid "270C7DEA-A549-F134-20E9-E6B1ADCD7C47";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringBlock";
	rename -uid "8587AFEA-8A4C-9CCB-1B6F-CC96B6CD213C";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringBlock0";
	rename -uid "01A6169E-BE4F-B267-D748-E78B4867D29D";
	setAttr ".i2" 0.38;
createNode multDL -n "StockInlaidCorkFloorCoveringBlock1";
	rename -uid "E87632E0-F345-C49F-4854-FA9B21AB7626";
	setAttr ".i2" 0.17;
createNode multDL -n "StockInlaidCorkFloorCoveringBlock2";
	rename -uid "013F70CB-B742-2EE7-58BA-1A83EAB3BD4D";
	setAttr ".i2" 0.45;
createNode ramp -n "StockInlaidCorkFloorCoveringBorder";
	rename -uid "9605DE7C-2F4B-F49C-C820-148D2D8D0D39";
	setAttr ".in" 2;
	setAttr -s 5 ".cel";
	setAttr ".cel[0].ep" 0.15999999642372131;
	setAttr ".cel[0].ec" -type "float3" 0.1 0.1 0.1 ;
	setAttr ".cel[1].ep" 0.23000000417232513;
	setAttr ".cel[1].ec" -type "float3" 0.15000001 0.15000001 0.15000001 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.85000002 0.85000002 0.85000002 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.81 0.81 0.81 ;
	setAttr ".cel[4].ep" 0.56999999284744263;
	setAttr ".cel[4].ec" -type "float3" 0.44999999 0.44999999 0.44999999 ;
createNode blendColors -n "StockInlaidCorkFloorCoveringCorkMix";
	rename -uid "7448A819-F54D-7E05-9291-57A0535CBA63";
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringPressedGranules";
	rename -uid "B772DAAA-F140-1841-D7CB-4299378E1437";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringPressedGranules0";
	rename -uid "91D42B62-054C-871B-EF0C-F8B729300580";
	setAttr ".i2" 0.54;
createNode multDL -n "StockInlaidCorkFloorCoveringPressedGranules1";
	rename -uid "3F562DFC-2E41-C3B3-7231-30828CE4B2CD";
	setAttr ".i2" 0.3;
createNode multDL -n "StockInlaidCorkFloorCoveringPressedGranules2";
	rename -uid "287B6B45-DE41-C4CE-A226-F2A22128659A";
	setAttr ".i2" 0.16;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringImpression";
	rename -uid "6F8D34F6-3045-1034-B885-45A358350433";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringImpression0";
	rename -uid "11C46DF8-BF44-DE35-21CF-0F8650E53472";
	setAttr ".i2" 0.7;
createNode multDL -n "StockInlaidCorkFloorCoveringImpression1";
	rename -uid "42797CAB-0040-98B7-6276-C1A4C1B6D399";
	setAttr ".i2" 0.14;
createNode multDL -n "StockInlaidCorkFloorCoveringImpression2";
	rename -uid "EFE9CD35-134B-AB26-94BD-1DA142EB9C3C";
	setAttr ".i2" 0.1;
createNode multDL -n "StockInlaidCorkFloorCoveringImpression3";
	rename -uid "06FBC8F5-8740-FAC4-5D98-3AAD731C319E";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringContact";
	rename -uid "3BE98381-214B-8732-FAD7-538CD8939B5D";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringContact0";
	rename -uid "50625CF4-1D44-5D1D-B399-9FB28A7D3A37";
	setAttr ".i2" 0.66;
createNode multDL -n "StockInlaidCorkFloorCoveringContact1";
	rename -uid "0500910C-F84F-13C7-D63F-04BC7F36ED4C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockInlaidCorkFloorCoveringContact2";
	rename -uid "1B88081C-1047-F541-4D34-A5A65F736A52";
	setAttr ".i2" 0.17;
createNode multDL -n "StockInlaidCorkFloorCoveringContact3";
	rename -uid "3E7E81F3-6B44-0452-881A-1BAA2CA26D36";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockInlaidCorkFloorCoveringSizing";
	rename -uid "2C161B1E-BF46-CBFF-4A1B-008248344E7E";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockInlaidCorkFloorCoveringSizing0";
	rename -uid "F1F168E4-8849-3146-F3DC-C99BFC5D0776";
	setAttr ".i2" 0.56;
createNode multDL -n "StockInlaidCorkFloorCoveringSizing1";
	rename -uid "2A475E90-AE4F-A0DB-858D-079FE4B64645";
	setAttr ".i2" 0.23;
createNode multDL -n "StockInlaidCorkFloorCoveringSizing2";
	rename -uid "FE71AB59-7A41-718D-9DB1-14BF55DF0741";
	setAttr ".i2" 0.13;
createNode multDL -n "StockInlaidCorkFloorCoveringSizing3";
	rename -uid "6FBA21C6-B24E-813A-5324-1686117C7D42";
	setAttr ".i2" 0.08;
createNode ramp -n "StockInlaidCorkFloorCoveringPigment";
	rename -uid "08ADCB0D-CF48-FC74-A77D-0A884DEAB394";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.017641954 0.014443844 0.011612245 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.066625938 0.049706567 0.036889449 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.46778381 0.18116425 0.056128491 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.65837485 0.41788507 0.17788842 ;
createNode ramp -n "StockInlaidCorkFloorCoveringScatter";
	rename -uid "14378275-5847-63DE-A5D9-02ABC463B991";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.48500001 0.48500001 0.48500001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.34 0.34 0.34 ;
createNode ramp -n "StockInlaidCorkFloorCoveringSection";
	rename -uid "19B28D2D-A842-B96B-E9CA-348E486DE8EB";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockInlaidCorkFloorCoveringStrike";
	rename -uid "2D22AC44-F142-07EE-474E-00B888071352";
	setAttr ".bd" 0.034000001847743988;
createNode aiStandardSurface -n "StockInlaidCorkFloorCovering";
	rename -uid "DA6242C8-4446-23AF-070F-6AA01A1D6CC4";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 19 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 19 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.019999999552965164;
	setAttr ".sheen_roughness" 0.42100000381469727;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.2199999988079071;
	setAttr ".coat_roughness" 0.34000000357627869;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"pigmented cork granulate, linseed cement and jute\", \"family\": \"floor covering\", \"finish\": \"pressure polished\", \"key\": \"InlaidCorkFloorCovering\", \"name\": \"Inlaid cork floor covering\", \"profile\": {\"chartCm\": [19.0, 19.0, 0.034], \"coat\": 0.22, \"coverage\": 1.0, \"detail\": \"cork\", \"formation\": [4, 4, 0], \"palette\": [\"24201c\", \"493f36\", \"b67643\", \"d4ad75\"], \"repeat\": \"paired placements\", \"roughRange\": [0.34, 0.63], \"section\": \"floor\", \"sheen\": 0.02, \"technique\": \"inlay\"}, \"source\": \"\", \"structure\": \"lozenge inlays pressed into the body of the goods\"}";
createNode shadingEngine -n "StockInlaidCorkFloorCoveringSG";
	rename -uid "1FEAFFE5-CD46-1488-6980-88A2B30676F6";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo11";
	rename -uid "558A5D90-6D40-A077-7279-8B9150BC85FB";
createNode polyPlane -n "polyPlane11";
	rename -uid "0435865B-494A-9507-EB8D-8C96E1D21378";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex35";
	rename -uid "606E291A-9E4D-9AB0-819F-5AB4B302789D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.038 0 ;
	setAttr ".rs" 1532361033;
createNode polyMoveVertex -n "polyMoveVertex36";
	rename -uid "6E5846C0-C04A-FE92-FCA5-82A3FDF64D39";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.038 0 ;
	setAttr ".pvt" -type "float3" 0 -0.037999999 9.5 ;
	setAttr ".rs" 1238584722;
createNode multiplyDivide -n "StockInlaidCorkFloorCoveringReading";
	rename -uid "6C99E9EB-B945-6425-9595-71969E864F0B";
	setAttr ".i1" -type "float3" 0.06595239 0.61510837 1 ;
createNode fractal -n "StockEmbossedBookbindersClothFormation";
	rename -uid "D6D47B3A-1A42-AE25-9F85-E8996CDF804C";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockEmbossedBookbindersClothFormationChart";
	rename -uid "84F50113-3A44-DC8F-CD79-3784B0806DBE";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 6.6574244 4.489131 ;
createNode fractal -n "StockEmbossedBookbindersClothStriation";
	rename -uid "6DC3B855-A142-98BC-A079-A7AE91B2A94A";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedBookbindersClothStriationChart";
	rename -uid "B2BB3199-A247-2462-CE93-1ABFC45BFD63";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 12 ;
	setAttr ".of" -type "float2" 7.1040654 4.7903028 ;
createNode fractal -n "StockEmbossedBookbindersClothFibreTips";
	rename -uid "010217AF-0243-88BE-3AD8-82BB3A5B925F";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockEmbossedBookbindersClothFibreTipsChart";
	rename -uid "D3968E8B-8E47-DF69-976A-3DB226C1A787";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 92 120 ;
	setAttr ".of" -type "float2" 7.5507064 5.0914745 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothLoomEndSpacing";
	rename -uid "58D54DAF-A143-766B-4FC6-EAA9A4BAE99B";
	setAttr ".re" -type "float2" 92 1 ;
createNode ramp -n "StockEmbossedBookbindersClothLoomEnd";
	rename -uid "CAF075F6-4947-2598-4FC0-499EC9C8CCE5";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothLoomPickSpacing";
	rename -uid "7998363D-E94F-4E77-98BB-2BACDAFD09FB";
	setAttr ".re" -type "float2" 1 119 ;
createNode ramp -n "StockEmbossedBookbindersClothLoomPick";
	rename -uid "3FD7213C-8243-C2D4-2B7D-5892F6641025";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift0Spacing";
	rename -uid "5856F084-984E-4E25-0317-6FB84AC31CB8";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift0";
	rename -uid "2265AD48-C341-8CB5-6550-ADB8CEFF85A9";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift1Spacing";
	rename -uid "8BC5D5D2-5A4B-15D4-2662-F7848CDF0C18";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift1";
	rename -uid "1143E82F-B946-8548-B4B2-448A5CB4C8DF";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift2Spacing";
	rename -uid "4959B73D-D44C-82C2-B43E-4380868C4B3A";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift2";
	rename -uid "00222858-9C44-1F6F-C6BD-049415353EAD";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillLift3Spacing";
	rename -uid "37CD0068-0F48-098E-5641-A694AA7AA5FC";
	setAttr ".re" -type "float2" 23 1 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillLift3";
	rename -uid "56496615-3641-D29B-C289-0186E7EE1425";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothTwillShuttleSpacing";
	rename -uid "04F0D8EB-9243-C0FA-C79A-9DA71D7F9B87";
	setAttr ".re" -type "float2" 1 23 ;
createNode ramp -n "StockEmbossedBookbindersClothTwillShuttle";
	rename -uid "D1A91F22-CD4D-7271-FC82-87ADC1785569";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockEmbossedBookbindersClothFloat";
	rename -uid "C68A0006-3043-A817-67F1-BC80C708F9ED";
createNode plusMinusAverage -n "StockEmbossedBookbindersClothThread";
	rename -uid "8DD1D65A-B244-E4CA-4E81-D58F938A7718";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothThread0";
	rename -uid "CF26E288-B449-B6FD-11C1-F0A603E8730C";
	setAttr ".i2" 0.65;
createNode multDL -n "StockEmbossedBookbindersClothThread1";
	rename -uid "3BF1E1D1-364B-B1E5-E14F-17BD0AB1277B";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockEmbossedBookbindersClothWarpSpacing";
	rename -uid "F9533B0B-C14B-C0DD-8054-129D16A53F77";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "StockEmbossedBookbindersClothWarp";
	rename -uid "668F5DBA-064D-A4E7-3E99-E39823DA521E";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothFillSpacing";
	rename -uid "8AA40B2F-4D46-B67D-0FF1-F8B3B8D5BD71";
	setAttr ".re" -type "float2" 1 8 ;
createNode ramp -n "StockEmbossedBookbindersClothFill";
	rename -uid "29E99656-4E49-F285-84BF-4197F1A01F61";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothPatternLift0Spacing";
	rename -uid "F3293FC1-3949-D9A2-5F0E-928F3FCF95A2";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockEmbossedBookbindersClothPatternLift0";
	rename -uid "8C3C47FE-6D4F-C574-4FAD-7EA9B1996015";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothPatternLift1Spacing";
	rename -uid "AE6C1BDE-EF4F-15CE-16E5-16B7472B163B";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockEmbossedBookbindersClothPatternLift1";
	rename -uid "A51986B9-D344-7E1B-0232-6B9EF3184313";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockEmbossedBookbindersClothPatternShuttleSpacing";
	rename -uid "B2D29195-3F48-4D38-B04A-DAB510F92174";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockEmbossedBookbindersClothPatternShuttle";
	rename -uid "3B408535-184A-FDB0-D8A5-20BBF870A263";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockEmbossedBookbindersClothFloatRow";
	rename -uid "2D4DAAE8-9640-BB51-9E70-1A875EC406A1";
createNode place2dTexture -n "StockEmbossedBookbindersClothEmbossSpacing";
	rename -uid "E76D5F1B-074D-7FFD-90D2-F68D57A01476";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockEmbossedBookbindersClothEmboss";
	rename -uid "80FFC89F-BB4A-F5C4-0F48-E79A20988CBC";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode plusMinusAverage -n "StockEmbossedBookbindersClothCloth";
	rename -uid "6A772ACF-6A46-AFB3-E00A-9A86FCA066E2";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothCloth0";
	rename -uid "2704FB6D-7D43-1800-D3FE-F38A301F8BF6";
	setAttr ".i2" 0.29;
createNode multDL -n "StockEmbossedBookbindersClothCloth1";
	rename -uid "F253C91F-9148-18C1-D3B3-82B3E99368F5";
	setAttr ".i2" 0.71;
createNode blendColors -n "StockEmbossedBookbindersClothStamp";
	rename -uid "2F5A9AAE-F247-E369-E9EF-399086B7BF73";
createNode plusMinusAverage -n "StockEmbossedBookbindersClothImpression";
	rename -uid "28B447E0-494E-D154-23E5-D4A020AC9258";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothImpression0";
	rename -uid "36DD0548-8341-64DB-79C0-A7B56429860D";
	setAttr ".i2" 0.7;
createNode multDL -n "StockEmbossedBookbindersClothImpression1";
	rename -uid "5E4F0327-A148-1584-398B-36AFC9E065C2";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedBookbindersClothImpression2";
	rename -uid "9EDE590F-F247-16F1-05BC-D9B0D18637C5";
	setAttr ".i2" 0.1;
createNode multDL -n "StockEmbossedBookbindersClothImpression3";
	rename -uid "60EB51FB-C34C-D59C-F460-FB9C1171742C";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockEmbossedBookbindersClothContact";
	rename -uid "7910570D-5643-A207-7DD4-EDB4DF07AAD6";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothContact0";
	rename -uid "A3E452EF-F04B-A837-C927-929D7C882A1E";
	setAttr ".i2" 0.66;
createNode multDL -n "StockEmbossedBookbindersClothContact1";
	rename -uid "AEAE623D-4548-D26B-A1FF-06A515C84B3D";
	setAttr ".i2" 0.14;
createNode multDL -n "StockEmbossedBookbindersClothContact2";
	rename -uid "57CAF8B1-6144-3AC5-2C4B-B398E2D8AF2C";
	setAttr ".i2" 0.17;
createNode multDL -n "StockEmbossedBookbindersClothContact3";
	rename -uid "D8F37AC4-7343-FEB6-4D45-D781D15EF323";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockEmbossedBookbindersClothSizing";
	rename -uid "1FA6CC74-C743-097A-29B0-F799C8FE9917";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockEmbossedBookbindersClothSizing0";
	rename -uid "2CFF6A74-5E49-B41E-D9F9-65B28963C4FA";
	setAttr ".i2" 0.56;
createNode multDL -n "StockEmbossedBookbindersClothSizing1";
	rename -uid "32F104C5-2C4E-DBAD-FC72-919595FC6C9B";
	setAttr ".i2" 0.23;
createNode multDL -n "StockEmbossedBookbindersClothSizing2";
	rename -uid "DDF39770-B64F-845E-13FE-E08E75A9F496";
	setAttr ".i2" 0.13;
createNode multDL -n "StockEmbossedBookbindersClothSizing3";
	rename -uid "ED759C0E-CB4B-6F6D-A957-7EA60B738FE7";
	setAttr ".i2" 0.08;
createNode ramp -n "StockEmbossedBookbindersClothPigment";
	rename -uid "FB6580E2-9940-C762-209B-6B865F0100DE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0080231931 0.0091340588 0.016807375 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.023153367 0.031896032 0.059511237 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.052860647 0.066625938 0.12213878 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.13843161 0.16513219 0.28314874 ;
createNode ramp -n "StockEmbossedBookbindersClothScatter";
	rename -uid "E5CF3D09-CC4B-190E-0CEE-C3A27B5E376D";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.505 0.505 0.505 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.34999999 0.34999999 0.34999999 ;
createNode ramp -n "StockEmbossedBookbindersClothSection";
	rename -uid "143563D7-5940-3EA9-F50C-259CC2DA2772";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockEmbossedBookbindersClothStrike";
	rename -uid "F8B26450-0E48-FF30-5774-16835DB311CA";
	setAttr ".bd" 0.037000000476837158;
createNode aiStandardSurface -n "StockEmbossedBookbindersCloth";
	rename -uid "129CEB5E-F34C-2288-0A87-26BF5AE0D09D";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.4 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.4 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.10999999940395355;
	setAttr ".sheen_roughness" 0.47049999237060547;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.17000000178813934;
	setAttr ".coat_roughness" 0.34999999403953552;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cotton plain cloth, starch, pigment\", \"family\": \"binding cloth\", \"finish\": \"steam embossing\", \"key\": \"EmbossedBookbindersCloth\", \"name\": \"Embossed bookbinders cloth\", \"profile\": {\"chartCm\": [3.4, 3.4, 0.037], \"coat\": 0.17, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [8, 8, 0], \"palette\": [\"161823\", \"2a3245\", \"414962\", \"687191\"], \"repeat\": \"paired placements\", \"roughRange\": [0.35, 0.66], \"section\": \"wrap\", \"sheen\": 0.11, \"technique\": \"bookgrain\"}, \"source\": \"\", \"structure\": \"loose diagonal grain stamped over filled cotton\"}";
createNode shadingEngine -n "StockEmbossedBookbindersClothSG";
	rename -uid "F45185F8-5840-751E-5726-10A65AD61437";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo12";
	rename -uid "6CAE3FF4-D44E-967D-F8BA-5D9F3D4017FF";
createNode polyPlane -n "polyPlane12";
	rename -uid "F6DE7C3B-9B40-B20A-40D1-E2AC440C34C5";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex37";
	rename -uid "EE9C9864-0140-F89C-CC0D-8CA231023799";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.272 0 ;
	setAttr ".rs" 1872322574;
createNode polyMoveVertex -n "polyMoveVertex38";
	rename -uid "A3590713-8442-84F7-C52A-939B5ABA6937";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.12239999999999998 0 ;
	setAttr ".pvt" -type "float3" 0 -0.27200001 1.7 ;
	setAttr ".rs" 1628353932;
createNode polyMoveVertex -n "polyMoveVertex39";
	rename -uid "B4F35AB0-2043-5630-2C43-0F9504697A7E";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0408 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1224 1.4166667 ;
	setAttr ".rs" 1796547658;
createNode polyMoveVertex -n "polyMoveVertex40";
	rename -uid "F3901FCB-0744-0F5D-4912-648E9AF1EEFC";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0204 0 ;
	setAttr ".pvt" -type "float3" 0 -0.040800001 1.1333334 ;
	setAttr ".rs" 1502758451;
createNode polyMoveVertex -n "polyMoveVertex41";
	rename -uid "D52625A9-1949-14C6-DDC9-128037B7E07A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.061199999999999991 0 ;
	setAttr ".pvt" -type "float3" 0 0.020400001 -1.1333332 ;
	setAttr ".rs" 835468979;
createNode polyMoveVertex -n "polyMoveVertex42";
	rename -uid "F881AA1B-4946-9540-090A-DEAC4C999EFB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.11900000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 0.0612 -1.4166665 ;
	setAttr ".rs" 2008381502;
createNode multiplyDivide -n "StockEmbossedBookbindersClothReading";
	rename -uid "4973A15E-7543-CC24-CE06-328B80F5EEA5";
	setAttr ".i1" -type "float3" 0.030304058 0.65887254 1 ;
createNode fractal -n "StockNeedlepointCanvasFormation";
	rename -uid "0F8E2427-404E-5CB3-3176-05910A65EC91";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockNeedlepointCanvasFormationChart";
	rename -uid "D310C243-F04C-693E-761E-9EBDF66661D3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.8465483 1.91944 ;
createNode fractal -n "StockNeedlepointCanvasStriation";
	rename -uid "C7D39FF2-4749-69BE-C685-1AAE2C348908";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockNeedlepointCanvasStriationChart";
	rename -uid "87FF0419-C44F-42C5-A4D7-178B8F5C775C";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 12 ;
	setAttr ".of" -type "float2" 3.2931893 2.220612 ;
createNode fractal -n "StockNeedlepointCanvasFibreTips";
	rename -uid "8AEEE122-FB42-98F7-B8E0-D685984E4919";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockNeedlepointCanvasFibreTipsChart";
	rename -uid "37D56523-284C-40D6-50AE-66A99C3FE4B3";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 70 80 ;
	setAttr ".of" -type "float2" 3.7398303 2.5217841 ;
createNode place2dTexture -n "StockNeedlepointCanvasLoomEndSpacing";
	rename -uid "21943731-C74C-CE5E-BF58-EE88CDE07724";
	setAttr ".re" -type "float2" 70 1 ;
createNode ramp -n "StockNeedlepointCanvasLoomEnd";
	rename -uid "9F1F7063-A04F-CA67-ED87-98B0F129D4AA";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockNeedlepointCanvasLoomPickSpacing";
	rename -uid "DE63E120-A644-8EA2-B48B-D19DAE80134C";
	setAttr ".re" -type "float2" 1 80 ;
createNode ramp -n "StockNeedlepointCanvasLoomPick";
	rename -uid "AE028425-6443-D219-5191-7D920943E51F";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift0Spacing";
	rename -uid "C41D8F6C-DB4D-8D81-984D-3695E9194BE3";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift0";
	rename -uid "25D94DA7-B146-8D88-21D1-BBA3D3F2E579";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift1Spacing";
	rename -uid "F2F82FE8-5447-FDE1-6344-E583F0E7A5A4";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift1";
	rename -uid "B80C111B-0C4C-0FAB-4642-7EBED0F225A5";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift2Spacing";
	rename -uid "62ABC348-4746-DCB3-64E2-9189B77A1FAC";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift2";
	rename -uid "2C133A5B-244F-5F58-DB46-009488CA3283";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillLift3Spacing";
	rename -uid "81C205AB-B440-A57A-958D-DF805CC4666B";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockNeedlepointCanvasTwillLift3";
	rename -uid "7B327B0E-C64C-CA64-5C07-C98BCECE0EB6";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockNeedlepointCanvasTwillShuttleSpacing";
	rename -uid "30C25AA2-2649-53CB-5DEA-0D8B867FA0F8";
	setAttr ".re" -type "float2" 1 18 ;
createNode ramp -n "StockNeedlepointCanvasTwillShuttle";
	rename -uid "505FB24C-FD47-F666-880D-1ABCF86E347B";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockNeedlepointCanvasFloat";
	rename -uid "1DFF0293-8D4A-F9DB-7767-2187578C586B";
createNode plusMinusAverage -n "StockNeedlepointCanvasThread";
	rename -uid "5E059BD2-D546-DDFF-98BE-7E973F4FF2E0";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockNeedlepointCanvasThread0";
	rename -uid "A46D3417-EC4C-4B62-B3B0-189257072CA3";
	setAttr ".i2" 0.65;
createNode multDL -n "StockNeedlepointCanvasThread1";
	rename -uid "BBE4D05B-3844-8A52-3750-E1885317F35B";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockNeedlepointCanvasWarpSpacing";
	rename -uid "9AC05F74-2B48-2267-08F6-F08B98BAF936";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "StockNeedlepointCanvasWarp";
	rename -uid "8A9C57F2-8E41-4F3F-9D7B-D1B3F569587F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockNeedlepointCanvasFillSpacing";
	rename -uid "D4FE3C9E-E34D-11D3-B23F-E7977E4B5F60";
	setAttr ".re" -type "float2" 1 8 ;
createNode ramp -n "StockNeedlepointCanvasFill";
	rename -uid "959ED7BA-0542-4C2C-063C-7ABD8E2F3510";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockNeedlepointCanvasPatternLift0Spacing";
	rename -uid "B3E38028-8641-BDD2-3CD7-F68F21DDE6D1";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockNeedlepointCanvasPatternLift0";
	rename -uid "5DBA0ABA-C949-0450-E9BC-1EA00FC00E16";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockNeedlepointCanvasPatternLift1Spacing";
	rename -uid "D913C31C-FC4A-E0E5-3592-98A35853CCF0";
	setAttr ".re" -type "float2" 4 1 ;
createNode ramp -n "StockNeedlepointCanvasPatternLift1";
	rename -uid "3D42A75D-BB4B-833F-9A4A-1D9A6D2C9961";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockNeedlepointCanvasPatternShuttleSpacing";
	rename -uid "98E5CD0C-924C-13AB-12AA-3CA74743A5A6";
	setAttr ".re" -type "float2" 1 4 ;
createNode ramp -n "StockNeedlepointCanvasPatternShuttle";
	rename -uid "8D3188F2-7642-39B5-367A-A58F34189A26";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockNeedlepointCanvasFloatRow";
	rename -uid "2A720DBB-4541-ED7A-BA0C-9692C7791BB9";
createNode place2dTexture -n "StockNeedlepointCanvasEmbossSpacing";
	rename -uid "FF6CCF30-5A4C-EC6A-02A7-E283D246C687";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockNeedlepointCanvasEmboss";
	rename -uid "BB1C8E27-974A-F68B-F5C6-01952C8EDCAA";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode plusMinusAverage -n "StockNeedlepointCanvasCrossed";
	rename -uid "B8A65D96-0740-1A01-E569-B095E0BE32B2";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockNeedlepointCanvasCrossed0";
	rename -uid "7B46E300-234F-82CF-8444-41976E4C9606";
	setAttr ".i2" 0.5;
createNode multDL -n "StockNeedlepointCanvasCrossed1";
	rename -uid "77E60653-4342-466D-24F8-FDB4E5E4E028";
	setAttr ".i2" 0.5;
createNode plusMinusAverage -n "StockNeedlepointCanvasPaired";
	rename -uid "0F9293C7-0D41-B378-7D5C-0389BAA394DD";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockNeedlepointCanvasPaired0";
	rename -uid "F44D227C-934B-C40E-C22D-4181BE07358C";
	setAttr ".i2" 0.61;
createNode multDL -n "StockNeedlepointCanvasPaired1";
	rename -uid "07F88284-DB4E-65F9-348D-B3990FF63CDD";
	setAttr ".i2" 0.39;
createNode plusMinusAverage -n "StockNeedlepointCanvasImpression";
	rename -uid "03802400-054F-E250-0446-75A9C4113292";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockNeedlepointCanvasImpression0";
	rename -uid "EEE9F15C-5543-7D7F-1054-D08A2C50815C";
	setAttr ".i2" 0.7;
createNode multDL -n "StockNeedlepointCanvasImpression1";
	rename -uid "0E201415-7545-5E6D-3BA6-84A69098572C";
	setAttr ".i2" 0.14;
createNode multDL -n "StockNeedlepointCanvasImpression2";
	rename -uid "83645AAE-0549-4E9E-AAAE-9D89A01504AC";
	setAttr ".i2" 0.1;
createNode multDL -n "StockNeedlepointCanvasImpression3";
	rename -uid "7ED85272-9C49-A4EA-5CE1-0AA07AD4ABDD";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockNeedlepointCanvasContact";
	rename -uid "60A4667B-9C46-3285-E72F-2C997F8882E7";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockNeedlepointCanvasContact0";
	rename -uid "13B503A5-924D-D531-BA77-8BB40E499EB9";
	setAttr ".i2" 0.66;
createNode multDL -n "StockNeedlepointCanvasContact1";
	rename -uid "9E76534A-334E-3760-3C50-518584BADB1E";
	setAttr ".i2" 0.14;
createNode multDL -n "StockNeedlepointCanvasContact2";
	rename -uid "CB4E1462-5541-EADF-11FD-819E6C23FB24";
	setAttr ".i2" 0.17;
createNode multDL -n "StockNeedlepointCanvasContact3";
	rename -uid "5C9D5306-884B-1E61-2C73-4480AEBE69CA";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockNeedlepointCanvasSizing";
	rename -uid "20122162-6E4A-567C-971D-C8BB693FE5A9";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockNeedlepointCanvasSizing0";
	rename -uid "4287120A-0141-7321-441D-0DB6CE631077";
	setAttr ".i2" 0.56;
createNode multDL -n "StockNeedlepointCanvasSizing1";
	rename -uid "9009385A-4942-9011-206D-82B2DCE5BD47";
	setAttr ".i2" 0.23;
createNode multDL -n "StockNeedlepointCanvasSizing2";
	rename -uid "C5C3499A-E942-D374-C20E-ED956B2A0E5B";
	setAttr ".i2" 0.13;
createNode multDL -n "StockNeedlepointCanvasSizing3";
	rename -uid "6C2907E7-0E4B-3C79-ED9E-049DB12DE7BA";
	setAttr ".i2" 0.08;
createNode ramp -n "StockNeedlepointCanvasPigment";
	rename -uid "FB4D4369-4948-23C1-4B64-818A0B866501";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.12743768 0.08021982 0.043735031 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.29177064 0.22322796 0.13563333 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.47932017 0.40197778 0.2704978 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.7011019 0.60382736 0.41788507 ;
createNode ramp -n "StockNeedlepointCanvasScatter";
	rename -uid "8005B791-A74B-C552-BE54-30BA88FC4AE2";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.87 0.87 0.87 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.74000001 0.74000001 0.74000001 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.61000001 0.61000001 0.61000001 ;
createNode ramp -n "StockNeedlepointCanvasSection";
	rename -uid "7C151E99-3145-D9AF-F5C1-7E8A82C33FEC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode ramp -n "StockNeedlepointCanvasOpacity";
	rename -uid "817AAB23-BE41-A06A-897D-2EA6DDAEB4F2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.0060000001 0.0060000001 0.0060000001 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.54000002145767212;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode bump2d -n "StockNeedlepointCanvasStrike";
	rename -uid "82630863-7846-E4A1-E027-09B5D04A791A";
	setAttr ".bd" 0.064000003039836884;
createNode aiStandardSurface -n "StockNeedlepointCanvas";
	rename -uid "E454E4E0-1E42-FDDC-22B3-D581B5FDC4AB";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.6 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.3 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.14000000059604645;
	setAttr ".sheen_roughness" 0.4869999885559082;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.0099999997764825821;
	setAttr ".coat_roughness" 0.61000001430511475;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"paired flax warp and weft\", \"family\": \"embroidery ground\", \"finish\": \"starched\", \"key\": \"NeedlepointCanvas\", \"name\": \"Needlepoint canvas\", \"profile\": {\"chartCm\": [2.6, 2.3, 0.064], \"coat\": 0.01, \"coverage\": 0.66, \"detail\": \"woven\", \"formation\": [8, 8, 0], \"palette\": [\"64503b\", \"938267\", \"b8aa8e\", \"daccad\"], \"repeat\": \"paired placements\", \"roughRange\": [0.61, 0.87], \"section\": \"wrap\", \"sheen\": 0.14, \"technique\": \"duo\"}, \"source\": \"\", \"structure\": \"paired open mesh with crossing selvage ribs\"}";
createNode shadingEngine -n "StockNeedlepointCanvasSG";
	rename -uid "F018E1A9-7B4D-A167-34C4-8FBD83121074";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo13";
	rename -uid "0862A41E-DE4B-2C3C-D886-F38D2E497297";
createNode polyPlane -n "polyPlane13";
	rename -uid "C9393F5A-0646-8A96-897F-139923C6BF2A";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex43";
	rename -uid "4A0A32F7-E644-E8B0-0B89-60AF6DFDCC28";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.184 0 ;
	setAttr ".rs" 1300555129;
createNode polyMoveVertex -n "polyMoveVertex44";
	rename -uid "86B67768-594E-57E9-8CC3-F29EB06A14BB";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.082799999999999985 0 ;
	setAttr ".pvt" -type "float3" 0 -0.184 1.15 ;
	setAttr ".rs" 777537160;
createNode polyMoveVertex -n "polyMoveVertex45";
	rename -uid "3022AEAE-414A-AF6F-4740-4D99AAE03C54";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0276 0 ;
	setAttr ".pvt" -type "float3" 0 -0.082800001 0.95833331 ;
	setAttr ".rs" 1158609448;
createNode polyMoveVertex -n "polyMoveVertex46";
	rename -uid "82C72096-E34D-C8E0-6F9F-2C9057FF2184";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0138 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0276 0.76666665 ;
	setAttr ".rs" 977225980;
createNode polyMoveVertex -n "polyMoveVertex47";
	rename -uid "BFF7DA0D-884B-2E1F-0756-7197976C8928";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.041399999999999992 0 ;
	setAttr ".pvt" -type "float3" 0 0.0138 -0.76666665 ;
	setAttr ".rs" 862593325;
createNode polyMoveVertex -n "polyMoveVertex48";
	rename -uid "9BE03C0C-6F43-F292-590A-68AFE42BF50B";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0805 0 ;
	setAttr ".pvt" -type "float3" 0 0.0414 -0.95833337 ;
	setAttr ".rs" 516311025;
createNode multiplyDivide -n "StockNeedlepointCanvasReading";
	rename -uid "F7653E88-8847-CD03-5704-0ABC4EB2D7A5";
createNode fractal -n "StockBerlinWoolWorkFormation";
	rename -uid "7CB6DCC1-F94F-7FD3-9CF2-08A92DE618C9";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockBerlinWoolWorkFormationChart";
	rename -uid "019A66E0-0C4B-0EC9-7135-2E929EC34A03";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.3741255 1.6008834 ;
createNode fractal -n "StockBerlinWoolWorkStriation";
	rename -uid "E8A9E1A1-0B4F-A8A9-D4B0-6AA21205B948";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBerlinWoolWorkStriationChart";
	rename -uid "79DF71A9-3F43-E8C6-AFA8-64B88582CD20";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 10 12 ;
	setAttr ".of" -type "float2" 2.8207664 1.9020554 ;
createNode fractal -n "StockBerlinWoolWorkFibreTips";
	rename -uid "B01D99DC-8A4F-0EAF-E556-C383BDE94D62";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockBerlinWoolWorkFibreTipsChart";
	rename -uid "BB43455C-2043-69EE-0270-E4AB15EE4FD1";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 108 28 ;
	setAttr ".of" -type "float2" 3.2674074 2.2032273 ;
createNode place2dTexture -n "StockBerlinWoolWorkGuardHairSpacing";
	rename -uid "94457890-EA4A-81B6-76FB-D980B2F1D017";
	setAttr ".re" -type "float2" 108 1 ;
createNode ramp -n "StockBerlinWoolWorkGuardHair";
	rename -uid "7B88C58F-204A-981F-6A81-43B368184847";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode fractal -n "StockBerlinWoolWorkUndercoat";
	rename -uid "51FE0405-3149-D29E-8DAB-A4B8B5E4779B";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockBerlinWoolWorkUndercoatChart";
	rename -uid "655F31C4-E648-CDA2-B217-A1B6D746DE76";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 78 46 ;
	setAttr ".of" -type "float2" 3.7140486 2.5043993 ;
createNode plusMinusAverage -n "StockBerlinWoolWorkPoints";
	rename -uid "1A5E3F34-7A42-D6C8-B08C-2A9D2677A32E";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBerlinWoolWorkPoints0";
	rename -uid "EB1F1208-C34C-C13B-3849-8B9553C40ACC";
	setAttr ".i2" 0.57;
createNode multDL -n "StockBerlinWoolWorkPoints1";
	rename -uid "809CC15D-6E4D-2077-4023-C7922C919E53";
	setAttr ".i2" 0.43;
createNode blendColors -n "StockBerlinWoolWorkCombDirection";
	rename -uid "369844BB-7440-3AAA-51EF-C4A304FED2BB";
createNode place2dTexture -n "StockBerlinWoolWorkWarpSpacing";
	rename -uid "20564F1B-714F-8E3A-27B2-92A2ABFCF6B0";
	setAttr ".re" -type "float2" 8 1 ;
createNode ramp -n "StockBerlinWoolWorkWarp";
	rename -uid "904387BE-3D4B-6DB9-9570-F7B4EE021A98";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockBerlinWoolWorkFillSpacing";
	rename -uid "DFD0DDC2-674F-7105-11E7-409C13DF6024";
	setAttr ".re" -type "float2" 1 8 ;
createNode ramp -n "StockBerlinWoolWorkFill";
	rename -uid "9F3CE4E0-5E48-2958-5365-E0A3B100DA1B";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift0Spacing";
	rename -uid "C544F4D6-8F4E-B649-82C9-0D8F1B6C32D3";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift0";
	rename -uid "3CA3CE07-6947-41FE-C5AC-CD98AAF26DE9";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift1Spacing";
	rename -uid "B9BAF8CE-D945-ECDF-541B-B780E09D54FF";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift1";
	rename -uid "2447DFA0-BD47-F1D3-9FFE-D59B0A94DEB5";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift2Spacing";
	rename -uid "4D9BDFD8-1F4E-2FA0-FA9B-4AB3A8D49249";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift2";
	rename -uid "0EAFD8FA-B340-B6CE-6E34-76A2B8C258AE";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternLift3Spacing";
	rename -uid "69D89A69-8E4C-A794-0626-B2B0215B8D72";
	setAttr ".re" -type "float2" 2 1 ;
createNode ramp -n "StockBerlinWoolWorkPatternLift3";
	rename -uid "CF2077BB-5F4F-8E71-6B2A-439A4B41775D";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockBerlinWoolWorkPatternShuttleSpacing";
	rename -uid "030EAAB3-D947-4038-A90D-5AA51EF8324F";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockBerlinWoolWorkPatternShuttle";
	rename -uid "E05B59A2-EC41-6493-80A3-D0AC75A3AB40";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockBerlinWoolWorkFloatRow";
	rename -uid "C8B147A6-874A-1FF6-42EC-1F8DE14E2190";
createNode place2dTexture -n "StockBerlinWoolWorkEmbossSpacing";
	rename -uid "8C18096E-D347-3CBB-D9A9-899C6D61A5D0";
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockBerlinWoolWorkEmboss";
	rename -uid "F83E6012-F44E-213C-C378-3D96467B7A1F";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockBerlinWoolWorkTentLoopSpacing";
	rename -uid "5AC298BD-0849-E975-0B72-759344071E88";
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 8 8 ;
createNode ramp -n "StockBerlinWoolWorkTentLoop";
	rename -uid "30AB3A41-4F45-ECF7-6C89-AB9B9066C289";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 6 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.12 0.12 0.12 ;
	setAttr ".cel[1].ep" 0.20999999344348907;
	setAttr ".cel[1].ec" -type "float3" 0.63 0.63 0.63 ;
	setAttr ".cel[2].ep" 0.38999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.82999998 0.82999998 0.82999998 ;
	setAttr ".cel[3].ep" 0.41600000858306885;
	setAttr ".cel[3].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[4].ep" 0.47999998927116394;
	setAttr ".cel[4].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[5].ep" 0.99000000953674316;
	setAttr ".cel[5].ec" -type "float3" 0.07 0.07 0.07 ;
createNode plusMinusAverage -n "StockBerlinWoolWorkNeedle";
	rename -uid "38E5D22C-9A42-91BA-7919-E29BEE63736D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockBerlinWoolWorkNeedle0";
	rename -uid "BDE8F316-7743-8D9C-EF6B-8291956E4514";
	setAttr ".i2" 0.69;
createNode multDL -n "StockBerlinWoolWorkNeedle1";
	rename -uid "ABD9C3DF-284A-46A1-EBB3-338F8BC0E9F6";
	setAttr ".i2" 0.31;
createNode blendColors -n "StockBerlinWoolWorkWoolColour";
	rename -uid "4DD69D10-D24E-9122-2C79-B6AB14D176ED";
createNode blendColors -n "StockBerlinWoolWorkSloping";
	rename -uid "F8196BF7-9143-E9E0-6250-D6A7447BBF0D";
createNode plusMinusAverage -n "StockBerlinWoolWorkImpression";
	rename -uid "6BDC1903-3841-95D2-6511-3C880E3369D4";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBerlinWoolWorkImpression0";
	rename -uid "C6E8AE6D-FF4E-C81E-D56F-AD893F99BCC9";
	setAttr ".i2" 0.7;
createNode multDL -n "StockBerlinWoolWorkImpression1";
	rename -uid "DD0E3BFD-5E48-C740-BF4B-368C8D4690EE";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBerlinWoolWorkImpression2";
	rename -uid "E807A7D2-C848-852A-A143-869092F13AD0";
	setAttr ".i2" 0.1;
createNode multDL -n "StockBerlinWoolWorkImpression3";
	rename -uid "BEA3A7FF-5446-3C8C-3EEB-87AE93CEAEBC";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockBerlinWoolWorkContact";
	rename -uid "3A93C664-E443-BBD5-C8BA-9D8F3C1145AD";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBerlinWoolWorkContact0";
	rename -uid "F1A59189-0640-4F66-97C8-A3933C6C6D99";
	setAttr ".i2" 0.66;
createNode multDL -n "StockBerlinWoolWorkContact1";
	rename -uid "40C99D0E-EE42-F2C9-8B31-818DF3CD9E9E";
	setAttr ".i2" 0.14;
createNode multDL -n "StockBerlinWoolWorkContact2";
	rename -uid "40B2FAC0-5743-5D01-B0D6-ED8A83BE0160";
	setAttr ".i2" 0.17;
createNode multDL -n "StockBerlinWoolWorkContact3";
	rename -uid "F94442F2-6C42-DD35-0D04-BD972BCE2DC1";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockBerlinWoolWorkSizing";
	rename -uid "F1CE9917-E24B-3C73-67CA-32B6672428AB";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockBerlinWoolWorkSizing0";
	rename -uid "4FB0B261-024D-78EF-B0CD-59AD2E0CDB76";
	setAttr ".i2" 0.56;
createNode multDL -n "StockBerlinWoolWorkSizing1";
	rename -uid "9C7C25FC-454A-321C-20CE-EFAF8CB2349F";
	setAttr ".i2" 0.23;
createNode multDL -n "StockBerlinWoolWorkSizing2";
	rename -uid "AEB869A3-B643-6DDF-054F-65B82444254B";
	setAttr ".i2" 0.13;
createNode multDL -n "StockBerlinWoolWorkSizing3";
	rename -uid "A483E418-564C-6EE7-DCDD-F7B77439EF84";
	setAttr ".i2" 0.08;
createNode ramp -n "StockBerlinWoolWorkPigment";
	rename -uid "F7D277F7-CF40-5A12-EDBF-E98E89E6B86A";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.025186859 0.014443844 0.022173885 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.11697067 0.036889449 0.054480277 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.39675522 0.13013647 0.11697067 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.57112485 0.3277781 0.15592647 ;
createNode ramp -n "StockBerlinWoolWorkScatter";
	rename -uid "592545B4-6642-0BCB-45F5-49A836C8BD47";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.78500003 0.78500003 0.78500003 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.63 0.63 0.63 ;
createNode ramp -n "StockBerlinWoolWorkSection";
	rename -uid "E731EAAD-2A47-B6C7-1B53-8A8F739810CE";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockBerlinWoolWorkStrike";
	rename -uid "AE7163C3-184F-9AFE-4C94-79B18142C7CC";
	setAttr ".bd" 0.12300000339746475;
createNode aiStandardSurface -n "StockBerlinWoolWork";
	rename -uid "197593AF-B641-F44C-A0B2-50868C35BF43";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 3.5 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.5 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.69999998807907104;
	setAttr ".sheen_roughness" 0.79500001668930054;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.019999999552965164;
	setAttr ".coat_roughness" 0.62999999523162842;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"dyed wool, linen mesh\", \"family\": \"embroidery\", \"finish\": \"unclipped wool surface\", \"key\": \"BerlinWoolWork\", \"name\": \"Berlin wool work\", \"profile\": {\"chartCm\": [3.5, 3.5, 0.123], \"coat\": 0.02, \"coverage\": 1.0, \"detail\": \"tufts\", \"formation\": [8, 8, 0], \"palette\": [\"2c2029\", \"603642\", \"a96560\", \"c79b6e\"], \"repeat\": \"paired placements\", \"roughRange\": [0.63, 0.94], \"section\": \"wrap\", \"sheen\": 0.7, \"technique\": \"tent\"}, \"source\": \"\", \"structure\": \"alternating sloped tent stitches over doubled square ground\"}";
createNode shadingEngine -n "StockBerlinWoolWorkSG";
	rename -uid "AB5B4DD7-694B-46F1-A3A7-37BDCD8B0DD5";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo14";
	rename -uid "55DDD404-F84E-27A2-2DB1-D78FBD451B03";
createNode polyPlane -n "polyPlane14";
	rename -uid "97FC554A-784B-E81D-F109-1499A2419DDB";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex49";
	rename -uid "A125C555-D149-6EC7-BAC0-BBAE3239D8CE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.28 0 ;
	setAttr ".rs" 178391661;
createNode polyMoveVertex -n "polyMoveVertex50";
	rename -uid "8EDCFF13-7C4D-931E-457D-0EAB14C5AEFE";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.126 0 ;
	setAttr ".pvt" -type "float3" 0 -0.28 1.75 ;
	setAttr ".rs" 905366802;
createNode polyMoveVertex -n "polyMoveVertex51";
	rename -uid "004B48C5-BC41-3DDB-0390-45850866E690";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.042 0 ;
	setAttr ".pvt" -type "float3" 0 -0.126 1.4583334 ;
	setAttr ".rs" 1014396202;
createNode polyMoveVertex -n "polyMoveVertex52";
	rename -uid "4899A94B-6541-374C-150A-26937C05162A";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.021 0 ;
	setAttr ".pvt" -type "float3" 0 -0.041999999 1.1666667 ;
	setAttr ".rs" 622302802;
createNode polyMoveVertex -n "polyMoveVertex53";
	rename -uid "AB3F0DB0-5940-007B-B2C2-90AD590E3671";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.063 0 ;
	setAttr ".pvt" -type "float3" 0 0.021 -1.1666665 ;
	setAttr ".rs" 225388517;
createNode polyMoveVertex -n "polyMoveVertex54";
	rename -uid "7A54A067-9A45-161A-E032-0794BDED7F9D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.12250000000000001 0 ;
	setAttr ".pvt" -type "float3" 0 0.063000001 -1.4583333 ;
	setAttr ".rs" 464653706;
createNode multiplyDivide -n "StockBerlinWoolWorkReading";
	rename -uid "6157F924-4546-A88F-B46A-EF94E4D3A299";
	setAttr ".i1" -type "float3" 0.058727633 0.92380369 1 ;
createNode fractal -n "StockGuipureInsertionFormation";
	rename -uid "6E707301-8142-ECF3-7B04-7687CED615EA";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockGuipureInsertionFormationChart";
	rename -uid "3BCA37DC-C94D-4650-49F2-F491F390C02D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 2.292239 1.5456668 ;
createNode fractal -n "StockGuipureInsertionStriation";
	rename -uid "F9093279-8247-17E5-EEC9-D58724CC7F74";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGuipureInsertionStriationChart";
	rename -uid "EB45BCAE-474B-2D73-9D4A-80A5261D8E68";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 6 4 ;
	setAttr ".of" -type "float2" 2.7388799 1.8468388 ;
createNode fractal -n "StockGuipureInsertionFibreTips";
	rename -uid "DD46730E-D74A-BCFB-F8B9-0FAF6D973679";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockGuipureInsertionFibreTipsChart";
	rename -uid "4B3F359F-EC43-F341-CE8B-9CB52882EC20";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 260 70 ;
	setAttr ".of" -type "float2" 3.1855209 2.1480107 ;
createNode place2dTexture -n "StockGuipureInsertionLoomEndSpacing";
	rename -uid "F34D8CD3-3543-BF2A-B9B8-FABFCB66B56F";
	setAttr ".re" -type "float2" 261 1 ;
createNode ramp -n "StockGuipureInsertionLoomEnd";
	rename -uid "B4CC76EA-A54A-CEE7-F149-58B8C3CB3FD4";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockGuipureInsertionLoomPickSpacing";
	rename -uid "512F3959-3440-22ED-D9E2-EC86ABFC8546";
	setAttr ".re" -type "float2" 1 70 ;
createNode ramp -n "StockGuipureInsertionLoomPick";
	rename -uid "AA1C4A8E-874B-666F-338D-EEB2E711F8FA";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift0Spacing";
	rename -uid "6717E630-264C-7775-D49D-87ABF44905F5";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift0";
	rename -uid "2EBDCF2E-3A44-F8C6-F8DB-8D8CE6EFA81C";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift1Spacing";
	rename -uid "B2103E05-0045-88E0-9481-88B09234AA40";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift1";
	rename -uid "C272EF1A-4545-AE5C-C21B-5DB28604D570";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift2Spacing";
	rename -uid "1EDA0164-0146-7DB2-3FA2-E1B06463CD62";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift2";
	rename -uid "4413DEF7-3946-A6FA-4C9D-0482A1076147";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockGuipureInsertionTwillLift3Spacing";
	rename -uid "A3FCBFD8-7D40-FF8C-2C18-43B0E5868939";
	setAttr ".re" -type "float2" 18 1 ;
createNode ramp -n "StockGuipureInsertionTwillLift3";
	rename -uid "B5146302-0B45-8D1D-EAC8-5FBF986CBFAC";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockGuipureInsertionTwillShuttleSpacing";
	rename -uid "B892B84B-1B43-DDA1-6585-BBA342B965C1";
	setAttr ".re" -type "float2" 1 18 ;
createNode ramp -n "StockGuipureInsertionTwillShuttle";
	rename -uid "5FDBE09C-5245-C8B6-50F6-959DCD3B507E";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockGuipureInsertionFloat";
	rename -uid "60D10C7C-9148-1D8E-8AE7-E8837D5E3035";
createNode plusMinusAverage -n "StockGuipureInsertionThread";
	rename -uid "581AD906-3E45-CDE1-5444-AB85A2949D93";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockGuipureInsertionThread0";
	rename -uid "1F3E1B9E-D94B-65D4-8788-0CB77EC17770";
	setAttr ".i2" 0.65;
createNode multDL -n "StockGuipureInsertionThread1";
	rename -uid "253F2E0C-6441-7502-055C-0692344A624F";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockGuipureInsertionRingsSpacing";
	rename -uid "C763E915-C24B-DAE6-1F48-199BDF39C773";
	setAttr ".re" -type "float2" 4 2 ;
createNode ramp -n "StockGuipureInsertionRings";
	rename -uid "E48974B5-6142-A645-079D-9BBABBE117EA";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.090000004 0.090000004 0.090000004 ;
	setAttr ".cel[1].ep" 0.18000000715255737;
	setAttr ".cel[1].ec" -type "float3" 0.22 0.22 0.22 ;
	setAttr ".cel[2].ep" 0.25999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.88 0.88 0.88 ;
	setAttr ".cel[3].ep" 0.31000000238418579;
	setAttr ".cel[3].ec" -type "float3" 0.94 0.94 0.94 ;
	setAttr ".cel[4].ep" 0.38999998569488525;
	setAttr ".cel[4].ec" -type "float3" 0.16 0.16 0.16 ;
	setAttr ".cel[5].ep" 0.43999999761581421;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockGuipureInsertionLoopsSpacing";
	rename -uid "11181A5C-864C-0925-7024-8295880D35A2";
	setAttr ".s" yes;
	setAttr ".re" -type "float2" 12 6 ;
createNode ramp -n "StockGuipureInsertionLoops";
	rename -uid "19105863-0941-C493-6747-5285FC0C3BF3";
	setAttr ".t" 4;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[1].ep" 0.075000002980232239;
	setAttr ".cel[1].ec" -type "float3" 0.91000003 0.91000003 0.91000003 ;
	setAttr ".cel[2].ep" 0.15999999642372131;
	setAttr ".cel[2].ec" -type "float3" 0.79000002 0.79000002 0.79000002 ;
	setAttr ".cel[3].ep" 0.20999999344348907;
	setAttr ".cel[3].ec" -type "float3" 0.50999999 0.50999999 0.50999999 ;
	setAttr ".cel[4].ep" 0.2800000011920929;
	setAttr ".cel[4].ec" -type "float3" 0.81999999 0.81999999 0.81999999 ;
	setAttr ".cel[5].ep" 0.40000000596046448;
	setAttr ".cel[5].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[6].ep" 0.99000000953674316;
	setAttr ".cel[6].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockGuipureInsertionLinksSpacing";
	rename -uid "8375D044-FC4D-2DF6-3F3D-168594B46B64";
	setAttr ".re" -type "float2" 1 2 ;
createNode ramp -n "StockGuipureInsertionLinks";
	rename -uid "953A0E7D-234B-3474-683D-BEA13DEBFB1A";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode plusMinusAverage -n "StockGuipureInsertionBridges";
	rename -uid "01AEDE91-EE45-E1C3-E84E-CA9324567B98";
	setAttr -s 3 ".i1";
	setAttr -s 3 ".i1";
createNode multDL -n "StockGuipureInsertionBridges0";
	rename -uid "F94DF0CB-FD41-AA01-79BE-668E038BABBB";
	setAttr ".i2" 0.54;
createNode multDL -n "StockGuipureInsertionBridges1";
	rename -uid "3DA1CECD-7D4E-3EED-3346-3B8C186AB6E2";
	setAttr ".i2" 0.31;
createNode multDL -n "StockGuipureInsertionBridges2";
	rename -uid "9AAF1757-FA4A-53D7-EE38-D1B680DF9133";
	setAttr ".i2" 0.15;
createNode blendColors -n "StockGuipureInsertionButtonhole";
	rename -uid "3230E88E-184B-09B9-FF07-DD848F6008E1";
createNode plusMinusAverage -n "StockGuipureInsertionImpression";
	rename -uid "F5B3A64F-C349-2289-94B7-169296C8F34B";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGuipureInsertionImpression0";
	rename -uid "AE2C1736-054B-4DE2-2E3C-B69D888ACE7F";
	setAttr ".i2" 0.7;
createNode multDL -n "StockGuipureInsertionImpression1";
	rename -uid "21F5C03C-D74E-4A0E-23A2-BEAB9833D845";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGuipureInsertionImpression2";
	rename -uid "DCAF9A1A-7F45-F998-9DAE-BAA53FB0E698";
	setAttr ".i2" 0.1;
createNode multDL -n "StockGuipureInsertionImpression3";
	rename -uid "B6F2A344-FE4C-7ED2-E8C8-56B379C20E40";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockGuipureInsertionContact";
	rename -uid "54985EC7-0D45-3BD4-4E8B-A38AA82900F2";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGuipureInsertionContact0";
	rename -uid "29B6EBC6-2848-3944-31D1-B19B7EA28769";
	setAttr ".i2" 0.66;
createNode multDL -n "StockGuipureInsertionContact1";
	rename -uid "8F93F9FD-654A-1533-CCA7-85BAD2145C05";
	setAttr ".i2" 0.14;
createNode multDL -n "StockGuipureInsertionContact2";
	rename -uid "63675500-6246-A784-3234-C180E5D01CBE";
	setAttr ".i2" 0.17;
createNode multDL -n "StockGuipureInsertionContact3";
	rename -uid "D8D6077F-D748-32DE-323A-B48CE6DCDF43";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockGuipureInsertionSizing";
	rename -uid "2F5B1AD5-0148-384A-4ACE-3EA45805C0E1";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockGuipureInsertionSizing0";
	rename -uid "67F7EFF8-F24E-D96A-061E-7494D0ED2E92";
	setAttr ".i2" 0.56;
createNode multDL -n "StockGuipureInsertionSizing1";
	rename -uid "9CBA60C3-3345-A185-2337-279F57384EB2";
	setAttr ".i2" 0.23;
createNode multDL -n "StockGuipureInsertionSizing2";
	rename -uid "A77D22AA-CA40-24A8-C1B4-F492DD3FB225";
	setAttr ".i2" 0.13;
createNode multDL -n "StockGuipureInsertionSizing3";
	rename -uid "61DDDD99-434C-32C6-FF4B-50910C87889F";
	setAttr ".i2" 0.08;
createNode ramp -n "StockGuipureInsertionPigment";
	rename -uid "FCDC858F-5941-961B-4106-2B81C306D542";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.14412847 0.10461649 0.068478167 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.36130679 0.32314321 0.25015828 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.69387174 0.64447969 0.52099556 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.88792312 0.838799 0.72305512 ;
createNode ramp -n "StockGuipureInsertionScatter";
	rename -uid "53248D26-E74E-2DB0-7EB6-0CBD30B94530";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.88999999 0.88999999 0.88999999 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.745 0.745 0.745 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.60000002 0.60000002 0.60000002 ;
createNode ramp -n "StockGuipureInsertionSection";
	rename -uid "E814360D-C544-FC5E-D35E-B586D3AF7AF4";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode ramp -n "StockGuipureInsertionOpacity";
	rename -uid "F2C406F5-5348-FA00-942F-D5AB033ACDFC";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.045000001788139343;
	setAttr ".cel[0].ec" -type "float3" 0.0060000001 0.0060000001 0.0060000001 ;
	setAttr ".cel[1].ep" 0.18999999761581421;
	setAttr ".cel[1].ec" -type "float3" 0.02 0.02 0.02 ;
	setAttr ".cel[2].ep" 0.34000000357627869;
	setAttr ".cel[2].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[3].ep" 0.54000002145767212;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode bump2d -n "StockGuipureInsertionStrike";
	rename -uid "EE0E0551-DC41-11BB-8F95-E68A0E485789";
	setAttr ".bd" 0.089000001549720764;
createNode aiStandardSurface -n "StockGuipureInsertion";
	rename -uid "DE15DCF4-0148-3BD0-A8C8-42BDE4529007";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 5.8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 2.9 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.14000000059604645;
	setAttr ".sheen" 0.36000001430511475;
	setAttr ".sheen_roughness" 0.60799998044967651;
	setAttr ".thin_walled" yes;
	setAttr ".coat_roughness" 0.60000002384185791;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"cotton cord, buttonhole stitching\", \"family\": \"trimming\", \"finish\": \"corded\", \"key\": \"GuipureInsertion\", \"name\": \"Guipure insertion\", \"profile\": {\"chartCm\": [5.8, 2.9, 0.089], \"coat\": 0.0, \"coverage\": 0.55, \"detail\": \"braid\", \"formation\": [4, 2, 0], \"palette\": [\"6a5b4a\", \"a29a89\", \"d9d2bf\", \"f2ecdd\"], \"repeat\": \"paired placements\", \"roughRange\": [0.6, 0.89], \"section\": \"wrap\", \"sheen\": 0.36, \"technique\": \"picot\"}, \"source\": \"\", \"structure\": \"linked raised coils joined by paired bars over openwork\"}";
createNode shadingEngine -n "StockGuipureInsertionSG";
	rename -uid "B3AD94EB-A74A-1806-0273-67939DDAC4D3";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo15";
	rename -uid "7BE25E4F-EC4A-CDE0-8C75-B689CC1B413E";
createNode polyPlane -n "polyPlane15";
	rename -uid "AD84577F-0441-FDB9-BD3C-43AED2C7E96B";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex55";
	rename -uid "76BC3877-5A45-6754-82DD-3AB9370BD43C";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.23199999999999998 0 ;
	setAttr ".rs" 1722288915;
createNode polyMoveVertex -n "polyMoveVertex56";
	rename -uid "097AA922-2349-F696-F635-96A0F9F76E64";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.10439999999999999 0 ;
	setAttr ".pvt" -type "float3" 0 -0.23199999 1.45 ;
	setAttr ".rs" 1132697815;
createNode polyMoveVertex -n "polyMoveVertex57";
	rename -uid "A40C02C9-8042-A120-9B96-11986812F609";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.0348 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1044 1.2083334 ;
	setAttr ".rs" 1436246176;
createNode polyMoveVertex -n "polyMoveVertex58";
	rename -uid "F94F8EAF-644F-6F0B-944C-638689A8BC9D";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0174 0 ;
	setAttr ".pvt" -type "float3" 0 -0.0348 0.9666667 ;
	setAttr ".rs" 1854627745;
createNode polyMoveVertex -n "polyMoveVertex59";
	rename -uid "EB417BC5-B648-98D5-0AE1-9E919E4D57C0";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.052199999999999996 0 ;
	setAttr ".pvt" -type "float3" 0 0.0174 -0.9666667 ;
	setAttr ".rs" 523481851;
createNode polyMoveVertex -n "polyMoveVertex60";
	rename -uid "74D97163-844A-18AD-867B-2A90D6D4C288";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.1015 0 ;
	setAttr ".pvt" -type "float3" 0 0.052200001 -1.2083333 ;
	setAttr ".rs" 1528040468;
createNode multiplyDivide -n "StockGuipureInsertionReading";
	rename -uid "476A5246-E642-EB6E-C97A-7197DE35566B";
createNode fractal -n "StockElasticBootGussetFormation";
	rename -uid "35D96C41-D043-447A-5E3E-3AB4FDF53767";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.57999998331069946;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
createNode place2dTexture -n "StockElasticBootGussetFormationChart";
	rename -uid "AAE5E928-7044-628C-352E-33BDB9E20B97";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 2 2 ;
	setAttr ".of" -type "float2" 3.7787957 2.5480585 ;
createNode fractal -n "StockElasticBootGussetStriation";
	rename -uid "6FC163C6-4749-60D2-819C-6CA55D286DEB";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 5;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockElasticBootGussetStriationChart";
	rename -uid "CD7AEABD-4742-D311-DD49-768DF3246447";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 16 22 ;
	setAttr ".of" -type "float2" 4.2254367 2.8492305 ;
createNode fractal -n "StockElasticBootGussetFibreTips";
	rename -uid "E1BE76D7-7045-16EB-140F-A48D377386F3";
	setAttr ".f" 0.51999998092651367;
	setAttr ".ra" 0.38999998569488525;
	setAttr ".lmx" 4;
	setAttr ".fr" 2.2790000438690186;
	setAttr ".in" yes;
createNode place2dTexture -n "StockElasticBootGussetFibreTipsChart";
	rename -uid "7C0BAEC4-7C4E-7D65-759C-B6B6B805410D";
	setAttr ".mu" yes;
	setAttr ".mv" yes;
	setAttr ".re" -type "float2" 76 112 ;
	setAttr ".of" -type "float2" 4.6720777 3.1504025 ;
createNode place2dTexture -n "StockElasticBootGussetLoomEndSpacing";
	rename -uid "B9C44D8C-E446-391D-6AA9-FBBA1806C90E";
	setAttr ".re" -type "float2" 76 1 ;
createNode ramp -n "StockElasticBootGussetLoomEnd";
	rename -uid "533FDFA5-5941-B03E-0529-9E82E42BBD8F";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
	setAttr ".cel[1].ep" 0.10000000149011612;
	setAttr ".cel[1].ec" -type "float3" 0.079999998 0.079999998 0.079999998 ;
	setAttr ".cel[2].ep" 0.28999999165534973;
	setAttr ".cel[2].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[3].ep" 0.43999999761581421;
	setAttr ".cel[3].ec" -type "float3" 0.44 0.44 0.44 ;
	setAttr ".cel[4].ep" 0.5;
	setAttr ".cel[4].ec" -type "float3" 0.23 0.23 0.23 ;
	setAttr ".cel[5].ep" 0.57999998331069946;
	setAttr ".cel[5].ec" -type "float3" 0.66000003 0.66000003 0.66000003 ;
	setAttr ".cel[6].ep" 0.75999999046325684;
	setAttr ".cel[6].ec" -type "float3" 0.89999998 0.89999998 0.89999998 ;
	setAttr ".cel[7].ep" 0.92000001668930054;
	setAttr ".cel[7].ec" -type "float3" 0.07 0.07 0.07 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.050000001 0.050000001 0.050000001 ;
createNode place2dTexture -n "StockElasticBootGussetLoomPickSpacing";
	rename -uid "5BC418E4-DE42-7E5B-96AC-0281DECA783B";
	setAttr ".re" -type "float2" 1 112 ;
createNode ramp -n "StockElasticBootGussetLoomPick";
	rename -uid "8A6426C6-A343-8FCA-067A-C885DBE0FFC9";
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift0Spacing";
	rename -uid "1FEA02C2-5A4E-0F77-5E7E-5D8B5E7B1D32";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift0";
	rename -uid "B70E757B-CB49-3A25-D0A4-94AC0293A093";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift1Spacing";
	rename -uid "6D4B0FBB-6544-B70B-6823-848AE6EBB403";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift1";
	rename -uid "BA75956A-2445-B8B7-08FE-9882A1298428";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift2Spacing";
	rename -uid "16D63D31-E844-E8E8-3BF2-14899D4A6B17";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift2";
	rename -uid "9F34CA7C-D444-7010-A1B8-58B1BB4AA39A";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockElasticBootGussetTwillLift3Spacing";
	rename -uid "ED23DBAB-A74A-9751-7532-40A99EF2195B";
	setAttr ".re" -type "float2" 19 1 ;
createNode ramp -n "StockElasticBootGussetTwillLift3";
	rename -uid "6C3F5F32-0A47-AA03-6665-E38290453C67";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[2].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[3].ep" 0.75;
	setAttr ".cel[3].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockElasticBootGussetTwillShuttleSpacing";
	rename -uid "3CF0EAEB-564B-6BC8-B4EE-6C9FE9C40715";
	setAttr ".re" -type "float2" 1 19 ;
createNode ramp -n "StockElasticBootGussetTwillShuttle";
	rename -uid "F92898C4-A645-D68D-DAA3-71B8239C8E45";
	setAttr ".in" 0;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.25;
	setAttr ".cel[2].ep" 0.5;
	setAttr ".cel[3].ep" 0.75;
createNode blendColors -n "StockElasticBootGussetFloat";
	rename -uid "837A2A99-4B4A-9D59-6A10-78979F71F4F1";
createNode plusMinusAverage -n "StockElasticBootGussetThread";
	rename -uid "021A5FD2-CB41-3BE5-0ED6-03834CD49B4D";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockElasticBootGussetThread0";
	rename -uid "CB99A1A0-C841-B61F-5FC1-30B23F5FC1FC";
	setAttr ".i2" 0.65;
createNode multDL -n "StockElasticBootGussetThread1";
	rename -uid "73E42157-494B-2135-B7A4-51BB64FE9A0B";
	setAttr ".i2" 0.35;
createNode place2dTexture -n "StockElasticBootGussetWarpSpacing";
	rename -uid "BAEE4E4E-E841-8434-1488-ACA02E9C7FA1";
	setAttr ".re" -type "float2" 12 1 ;
createNode ramp -n "StockElasticBootGussetWarp";
	rename -uid "65F4C6AC-7645-1163-74F6-9BA23648C7E9";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockElasticBootGussetFillSpacing";
	rename -uid "AE98C3B3-B84E-4979-8389-75B0C72794D2";
	setAttr ".re" -type "float2" 1 14 ;
createNode ramp -n "StockElasticBootGussetFill";
	rename -uid "BDF28BD2-904E-A4E2-BF3B-D9B0D2F49EC2";
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode place2dTexture -n "StockElasticBootGussetPatternLift0Spacing";
	rename -uid "912AAD74-204C-CD0B-1240-269D99A593D0";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockElasticBootGussetPatternLift0";
	rename -uid "6F833214-FA43-90A4-88AA-9C8B0A11F4F8";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 1 1 1 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 0 0 0 ;
createNode place2dTexture -n "StockElasticBootGussetPatternLift1Spacing";
	rename -uid "A4F07924-CE4B-8F85-956B-BAB7571653B0";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockElasticBootGussetPatternLift1";
	rename -uid "6D067079-4043-04F1-4A06-F9B9D90533B9";
	setAttr ".t" 1;
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0 0 0 ;
	setAttr ".cel[1].ep" 0.5;
	setAttr ".cel[1].ec" -type "float3" 1 1 1 ;
createNode place2dTexture -n "StockElasticBootGussetPatternShuttleSpacing";
	rename -uid "521E2619-3E48-9827-47BB-2DAAFA115CC9";
	setAttr ".re" -type "float2" 1 6 ;
createNode ramp -n "StockElasticBootGussetPatternShuttle";
	rename -uid "B49AA049-EB4B-1DDC-EC4D-E0AE9627D43D";
	setAttr ".in" 0;
	setAttr -s 2 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[1].ep" 0.5;
createNode blendColors -n "StockElasticBootGussetFloatRow";
	rename -uid "4234387A-8E47-BBC8-D460-EEA5D39C501C";
createNode place2dTexture -n "StockElasticBootGussetEmbossSpacing";
	rename -uid "2D7331AD-4149-D710-8D97-8895DB25EC9D";
	setAttr ".re" -type "float2" 12 14 ;
createNode ramp -n "StockElasticBootGussetEmboss";
	rename -uid "1A05C128-6441-041D-4A9C-6F98AC49DFF9";
	setAttr ".t" 2;
	setAttr ".in" 2;
	setAttr -s 9 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.14 0.14 0.14 ;
	setAttr ".cel[2].ep" 0.38199999928474426;
	setAttr ".cel[2].ec" -type "float3" 0.43000001 0.43000001 0.43000001 ;
	setAttr ".cel[3].ep" 0.44999998807907104;
	setAttr ".cel[3].ec" -type "float3" 0.13 0.13 0.13 ;
	setAttr ".cel[4].ep" 0.50999999046325684;
	setAttr ".cel[4].ec" -type "float3" 0.94999999 0.94999999 0.94999999 ;
	setAttr ".cel[5].ep" 0.56999999284744263;
	setAttr ".cel[5].ec" -type "float3" 0.27000001 0.27000001 0.27000001 ;
	setAttr ".cel[6].ep" 0.63300001621246338;
	setAttr ".cel[6].ec" -type "float3" 0.69 0.69 0.69 ;
	setAttr ".cel[7].ep" 0.73000001907348633;
	setAttr ".cel[7].ec" -type "float3" 0.2 0.2 0.2 ;
	setAttr ".cel[8].ep" 1;
	setAttr ".cel[8].ec" -type "float3" 0.059999999 0.059999999 0.059999999 ;
createNode place2dTexture -n "StockElasticBootGussetElasticCoreSpacing";
	rename -uid "93218C66-644B-107A-5C0A-69B19302D228";
	setAttr ".re" -type "float2" 6 1 ;
createNode ramp -n "StockElasticBootGussetElasticCore";
	rename -uid "11C734B3-6049-DBCB-2279-2AB3F56D5BAB";
	setAttr ".t" 1;
	setAttr ".in" 2;
	setAttr -s 7 ".cel";
	setAttr ".cel[0].ep" 0;
	setAttr ".cel[0].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
	setAttr ".cel[1].ep" 0.12999999523162842;
	setAttr ".cel[1].ec" -type "float3" 0.30000001 0.30000001 0.30000001 ;
	setAttr ".cel[2].ep" 0.31000000238418579;
	setAttr ".cel[2].ec" -type "float3" 0.80000001 0.80000001 0.80000001 ;
	setAttr ".cel[3].ep" 0.47999998927116394;
	setAttr ".cel[3].ec" -type "float3" 0.92000002 0.92000002 0.92000002 ;
	setAttr ".cel[4].ep" 0.68999999761581421;
	setAttr ".cel[4].ec" -type "float3" 0.70999998 0.70999998 0.70999998 ;
	setAttr ".cel[5].ep" 0.87999999523162842;
	setAttr ".cel[5].ec" -type "float3" 0.37 0.37 0.37 ;
	setAttr ".cel[6].ep" 1;
	setAttr ".cel[6].ec" -type "float3" 0.045000002 0.045000002 0.045000002 ;
createNode blendColors -n "StockElasticBootGussetRubber";
	rename -uid "7302727E-A647-9B55-0C49-C09423C0F8B0";
createNode plusMinusAverage -n "StockElasticBootGussetGather";
	rename -uid "1A11B4BC-BE4A-42AD-4268-1ABD8C92C448";
	setAttr -s 2 ".i1";
	setAttr -s 2 ".i1";
createNode multDL -n "StockElasticBootGussetGather0";
	rename -uid "BAD01B5D-D749-B470-8191-C2BDB58BA108";
	setAttr ".i2" 0.53;
createNode multDL -n "StockElasticBootGussetGather1";
	rename -uid "6A87D581-1F4D-C6CA-31BA-9A969DA0A871";
	setAttr ".i2" 0.47;
createNode plusMinusAverage -n "StockElasticBootGussetImpression";
	rename -uid "784A1659-3B43-0C62-A192-7F8E0F3305A5";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElasticBootGussetImpression0";
	rename -uid "0AFEEF71-984A-E1F9-E79A-97B28E6D3550";
	setAttr ".i2" 0.7;
createNode multDL -n "StockElasticBootGussetImpression1";
	rename -uid "B9636B25-3048-A076-E178-9DAF918E425D";
	setAttr ".i2" 0.14;
createNode multDL -n "StockElasticBootGussetImpression2";
	rename -uid "F32FFAA7-C84B-E366-08CF-338CE8C43191";
	setAttr ".i2" 0.1;
createNode multDL -n "StockElasticBootGussetImpression3";
	rename -uid "C4241889-6D4D-BF1C-FF81-A69A0A5979A3";
	setAttr ".i2" 0.06;
createNode plusMinusAverage -n "StockElasticBootGussetContact";
	rename -uid "91846AF8-384A-813A-546F-E7890A729379";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElasticBootGussetContact0";
	rename -uid "A50733E2-F24F-F294-5E94-DAABB4ADAE8D";
	setAttr ".i2" 0.66;
createNode multDL -n "StockElasticBootGussetContact1";
	rename -uid "F93FCEA9-D14B-B1F8-FFEC-7C87A25EF635";
	setAttr ".i2" 0.14;
createNode multDL -n "StockElasticBootGussetContact2";
	rename -uid "71C3B117-1D40-B8A5-F641-46B1494C2D36";
	setAttr ".i2" 0.17;
createNode multDL -n "StockElasticBootGussetContact3";
	rename -uid "E6367F7B-674A-00EB-BFF5-E1868B668C1D";
	setAttr ".i2" 0.03;
createNode plusMinusAverage -n "StockElasticBootGussetSizing";
	rename -uid "84CEFC80-384C-628B-7C7B-E19A5A0E2C78";
	setAttr -s 4 ".i1";
	setAttr -s 4 ".i1";
createNode multDL -n "StockElasticBootGussetSizing0";
	rename -uid "B3C8B128-2F41-FE9A-7B41-05B57B8E1479";
	setAttr ".i2" 0.56;
createNode multDL -n "StockElasticBootGussetSizing1";
	rename -uid "1DA07551-214F-DDC5-70F1-64993B117CC7";
	setAttr ".i2" 0.23;
createNode multDL -n "StockElasticBootGussetSizing2";
	rename -uid "07AAF518-5242-2456-43A0-25B4D612F671";
	setAttr ".i2" 0.13;
createNode multDL -n "StockElasticBootGussetSizing3";
	rename -uid "FCD99D6C-2847-A731-5212-55B9125C2CEF";
	setAttr ".i2" 0.08;
createNode ramp -n "StockElasticBootGussetPigment";
	rename -uid "247B259C-084C-2603-823B-278C941EBF58";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.10000000149011612;
	setAttr ".cel[0].ec" -type "float3" 0.0069954102 0.0065120906 0.0097212177 ;
	setAttr ".cel[1].ep" 0.33000001311302185;
	setAttr ".cel[1].ec" -type "float3" 0.020288562 0.015208514 0.020288562 ;
	setAttr ".cel[2].ep" 0.5899999737739563;
	setAttr ".cel[2].ec" -type "float3" 0.043735031 0.029556835 0.025186859 ;
	setAttr ".cel[3].ep" 0.8399999737739563;
	setAttr ".cel[3].ec" -type "float3" 0.093058966 0.064803265 0.046665087 ;
createNode ramp -n "StockElasticBootGussetScatter";
	rename -uid "8FEF526A-824F-758E-D90D-F9AC6A4A6735";
	setAttr ".in" 2;
	setAttr -s 3 ".cel";
	setAttr ".cel[0].ep" 0.085000000894069672;
	setAttr ".cel[0].ec" -type "float3" 0.83999997 0.83999997 0.83999997 ;
	setAttr ".cel[1].ep" 0.41999998688697815;
	setAttr ".cel[1].ec" -type "float3" 0.66500002 0.66500002 0.66500002 ;
	setAttr ".cel[2].ep" 0.88999998569488525;
	setAttr ".cel[2].ec" -type "float3" 0.49000001 0.49000001 0.49000001 ;
createNode ramp -n "StockElasticBootGussetSection";
	rename -uid "9A854A97-6C41-291F-84B0-9EBAA400DFE2";
	setAttr ".in" 2;
	setAttr -s 4 ".cel";
	setAttr ".cel[0].ep" 0.059999998658895493;
	setAttr ".cel[0].ec" -type "float3" 0.029999999 0.029999999 0.029999999 ;
	setAttr ".cel[1].ep" 0.27000001072883606;
	setAttr ".cel[1].ec" -type "float3" 0.23999999 0.23999999 0.23999999 ;
	setAttr ".cel[2].ep" 0.50999999046325684;
	setAttr ".cel[2].ec" -type "float3" 0.62 0.62 0.62 ;
	setAttr ".cel[3].ep" 0.92000001668930054;
	setAttr ".cel[3].ec" -type "float3" 0.97000003 0.97000003 0.97000003 ;
createNode bump2d -n "StockElasticBootGussetStrike";
	rename -uid "B3FB3714-CF49-E367-E9EC-8E974DCA3C84";
	setAttr ".bd" 0.064999997615814209;
createNode aiStandardSurface -n "StockElasticBootGusset";
	rename -uid "6D666EDE-0F4C-B8D3-523F-9996F65CB602";
	addAttr -ci true -k true -sn "widthCm" -ln "widthCm" -dv 2.8 -min 1e-05 -at "double";
	addAttr -ci true -k true -sn "heightCm" -ln "heightCm" -dv 3.2 -min 1e-05 -at "double";
	addAttr -ci true -sn "maker" -ln "maker" -dt "string";
	setAttr ".specular_anisotropy" 0.57999998331069946;
	setAttr ".sheen" 0.15999999642372131;
	setAttr ".sheen_roughness" 0.49799999594688416;
	setAttr ".thin_walled" yes;
	setAttr ".coat" 0.039999999105930328;
	setAttr ".coat_roughness" 0.49000000953674316;
	setAttr -k on ".widthCm";
	setAttr -k on ".heightCm";
	setAttr ".maker" -type "string" "{\"composition\": \"covered rubber threads, cotton web\", \"family\": \"boot cloth\", \"finish\": \"steam settled\", \"key\": \"ElasticBootGusset\", \"name\": \"Elastic boot gusset\", \"profile\": {\"chartCm\": [2.8, 3.2, 0.065], \"coat\": 0.04, \"coverage\": 1.0, \"detail\": \"woven\", \"formation\": [12, 14, 0], \"palette\": [\"141319\", \"272127\", \"3b302c\", \"56483d\"], \"repeat\": \"paired placements\", \"roughRange\": [0.49, 0.84], \"section\": \"wrap\", \"sheen\": 0.16, \"technique\": \"gusset\"}, \"source\": \"\", \"structure\": \"closely bound longitudinal elastic ribs with exposed picks\"}";
createNode shadingEngine -n "StockElasticBootGussetSG";
	rename -uid "DEC9422F-BE40-D679-96B1-A599A0F11D72";
	setAttr ".ihi" 0;
	setAttr ".ro" yes;
createNode materialInfo -n "materialInfo16";
	rename -uid "372C7501-5042-6BA0-E911-2ABE327FA755";
createNode polyPlane -n "polyPlane16";
	rename -uid "14FFA67F-0D40-4860-6450-FE82130646D5";
	setAttr ".sw" 12;
	setAttr ".sh" 12;
createNode polyMoveVertex -n "polyMoveVertex61";
	rename -uid "74EA72ED-394A-FC91-FDB2-ADB40E595CF7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[0:12]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.256 0 ;
	setAttr ".rs" 566178770;
createNode polyMoveVertex -n "polyMoveVertex62";
	rename -uid "BD144143-2B42-913F-0D7F-FB96B9046EE3";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[13:25]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.1152 0 ;
	setAttr ".pvt" -type "float3" 0 -0.25600001 1.6 ;
	setAttr ".rs" 822135970;
createNode polyMoveVertex -n "polyMoveVertex63";
	rename -uid "CB42071E-4448-3444-AF0B-2DBFA642DD31";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[26:38]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 -0.038400000000000004 0 ;
	setAttr ".pvt" -type "float3" 0 -0.1152 1.3333334 ;
	setAttr ".rs" 173991081;
createNode polyMoveVertex -n "polyMoveVertex64";
	rename -uid "FE73BD11-694C-D6E8-C47D-94B95664F9E7";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[130:142]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.019200000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 -0.038400002 1.0666666 ;
	setAttr ".rs" 987301507;
createNode polyMoveVertex -n "polyMoveVertex65";
	rename -uid "CAE8C079-FD40-61C4-8775-6F91626234D9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[143:155]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.0576 0 ;
	setAttr ".pvt" -type "float3" 0 0.019200001 -1.0666667 ;
	setAttr ".rs" 500044533;
createNode polyMoveVertex -n "polyMoveVertex66";
	rename -uid "9AA3B0A4-F847-0281-CD98-30BA698AA5B9";
	setAttr ".uopa" yes;
	setAttr ".ics" -type "componentList" 1 "vtx[156:168]";
	setAttr ".ix" -type "matrix" 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1;
	setAttr ".ws" yes;
	setAttr ".t" -type "double3" 0 0.11200000000000002 0 ;
	setAttr ".pvt" -type "float3" 0 0.057599999 -1.3333334 ;
	setAttr ".rs" 1708038767;
createNode multiplyDivide -n "StockElasticBootGussetReading";
	rename -uid "FF0CC432-1749-DAE8-0132-44AF330BEBFD";
	setAttr ".i1" -type "float3" 0.030063577 0.83999181 1 ;
createNode script -n "uiConfigurationScriptNode";
	rename -uid "43644238-9147-721D-D66D-EBBBC1BA1690";
	setAttr ".b" -type "string" "// Maya Mel UI Configuration File.\n// No UI generated in batch mode.\n";
	setAttr ".st" 3;
createNode script -n "sceneConfigurationScriptNode";
	rename -uid "FC4C38BA-0D45-F816-42FD-8B9D537884B5";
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
	setAttr -s 18 ".st";
select -ne :renderGlobalsList1;
select -ne :defaultShaderList1;
	setAttr -s 22 ".s";
select -ne :postProcessList1;
	setAttr -s 2 ".p";
select -ne :defaultRenderUtilityList1;
	setAttr -s 612 ".u";
select -ne :defaultRenderingList1;
select -ne :defaultTextureList1;
	setAttr -s 242 ".tx";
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
connectAttr "polyMoveVertex4.out" "StockFlockWallpaperBenchShape.i";
connectAttr "polyMoveVertex8.out" "StockPrintedWallpaperBenchShape.i";
connectAttr "polyMoveVertex12.out" "StockEmbossedPaperBenchShape.i";
connectAttr "polyMoveVertex16.out" "StockLincrustaBenchShape.i";
connectAttr "polyMoveVertex18.out" "StockPaintedFloorclothBenchShape.i";
connectAttr "polyMoveVertex20.out" "StockKamptuliconBenchShape.i";
connectAttr "polyMoveVertex22.out" "StockLinoleumBenchShape.i";
connectAttr "polyMoveVertex26.out" "StockPulpReliefCeilingPaperBenchShape.i";
connectAttr "polyMoveVertex30.out" "StockImitationGiltLeatherHangingBenchShape.i"
		;
connectAttr "polyMoveVertex34.out" "StockWoodgrainPaperHangingBenchShape.i";
connectAttr "polyMoveVertex36.out" "StockInlaidCorkFloorCoveringBenchShape.i";
connectAttr "polyMoveVertex42.out" "StockEmbossedBookbindersClothBenchShape.i";
connectAttr "polyMoveVertex48.out" "StockNeedlepointCanvasBenchShape.i";
connectAttr "polyMoveVertex54.out" "StockBerlinWoolWorkBenchShape.i";
connectAttr "polyMoveVertex60.out" "StockGuipureInsertionBenchShape.i";
connectAttr "polyMoveVertex66.out" "StockElasticBootGussetBenchShape.i";
relationship "link" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockFlockWallpaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPrintedWallpaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockEmbossedPaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockLincrustaSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPaintedFloorclothSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockKamptuliconSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockLinoleumSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockPulpReliefCeilingPaperSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockImitationGiltLeatherHangingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockWoodgrainPaperHangingSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockInlaidCorkFloorCoveringSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockEmbossedBookbindersClothSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockNeedlepointCanvasSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockBerlinWoolWorkSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockGuipureInsertionSG.message" ":defaultLightSet.message";
relationship "link" ":lightLinker1" "StockElasticBootGussetSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialShadingGroup.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" ":initialParticleSE.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockFlockWallpaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPrintedWallpaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockEmbossedPaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockLincrustaSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPaintedFloorclothSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockKamptuliconSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockLinoleumSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockPulpReliefCeilingPaperSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockImitationGiltLeatherHangingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockWoodgrainPaperHangingSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockInlaidCorkFloorCoveringSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockEmbossedBookbindersClothSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockNeedlepointCanvasSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockBerlinWoolWorkSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockGuipureInsertionSG.message" ":defaultLightSet.message";
relationship "shadowLink" ":lightLinker1" "StockElasticBootGussetSG.message" ":defaultLightSet.message";
connectAttr "layerManager.dli[0]" "defaultLayer.id";
connectAttr "renderLayerManager.rlmi[0]" "defaultRenderLayer.rlid";
connectAttr "StockFlockWallpaperFormationChart.o" "StockFlockWallpaperFormation.uv"
		;
connectAttr "StockFlockWallpaperFormationChart.ofs" "StockFlockWallpaperFormation.fs"
		;
connectAttr "StockFlockWallpaperStriationChart.o" "StockFlockWallpaperStriation.uv"
		;
connectAttr "StockFlockWallpaperStriationChart.ofs" "StockFlockWallpaperStriation.fs"
		;
connectAttr "StockFlockWallpaperFibreTipsChart.o" "StockFlockWallpaperFibreTips.uv"
		;
connectAttr "StockFlockWallpaperFibreTipsChart.ofs" "StockFlockWallpaperFibreTips.fs"
		;
connectAttr "StockFlockWallpaperGuardHairSpacing.o" "StockFlockWallpaperGuardHair.uv"
		;
connectAttr "StockFlockWallpaperGuardHairSpacing.ofs" "StockFlockWallpaperGuardHair.fs"
		;
connectAttr "StockFlockWallpaperUndercoatChart.o" "StockFlockWallpaperUndercoat.uv"
		;
connectAttr "StockFlockWallpaperUndercoatChart.ofs" "StockFlockWallpaperUndercoat.fs"
		;
connectAttr "StockFlockWallpaperPoints0.o" "StockFlockWallpaperPoints.i1[0]";
connectAttr "StockFlockWallpaperPoints1.o" "StockFlockWallpaperPoints.i1[1]";
connectAttr "StockFlockWallpaperGuardHair.ocr" "StockFlockWallpaperPoints0.i1";
connectAttr "StockFlockWallpaperFibreTips.ocr" "StockFlockWallpaperPoints1.i1";
connectAttr "StockFlockWallpaperPoints.o1" "StockFlockWallpaperCombDirection.c1r"
		;
connectAttr "StockFlockWallpaperUndercoat.ocr" "StockFlockWallpaperCombDirection.c2r"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperCombDirection.b"
		;
connectAttr "StockFlockWallpaperOutlineSpacing.o" "StockFlockWallpaperOutline.uv"
		;
connectAttr "StockFlockWallpaperOutlineSpacing.ofs" "StockFlockWallpaperOutline.fs"
		;
connectAttr "StockFlockWallpaperButtonSpacing.o" "StockFlockWallpaperButton.uv";
connectAttr "StockFlockWallpaperButtonSpacing.ofs" "StockFlockWallpaperButton.fs"
		;
connectAttr "StockFlockWallpaperPetalSpacing.o" "StockFlockWallpaperPetal.uv";
connectAttr "StockFlockWallpaperPetalSpacing.ofs" "StockFlockWallpaperPetal.fs";
connectAttr "StockFlockWallpaperBudSpacing.o" "StockFlockWallpaperBud.uv";
connectAttr "StockFlockWallpaperBudSpacing.ofs" "StockFlockWallpaperBud.fs";
connectAttr "StockFlockWallpaperLeaves0.o" "StockFlockWallpaperLeaves.i1[0]";
connectAttr "StockFlockWallpaperLeaves1.o" "StockFlockWallpaperLeaves.i1[1]";
connectAttr "StockFlockWallpaperPetal.ocr" "StockFlockWallpaperLeaves0.i1";
connectAttr "StockFlockWallpaperBud.ocr" "StockFlockWallpaperLeaves1.i1";
connectAttr "StockFlockWallpaperReedSpacing.o" "StockFlockWallpaperReed.uv";
connectAttr "StockFlockWallpaperReedSpacing.ofs" "StockFlockWallpaperReed.fs";
connectAttr "StockFlockWallpaperSizeBlock0.o" "StockFlockWallpaperSizeBlock.i1[0]"
		;
connectAttr "StockFlockWallpaperSizeBlock1.o" "StockFlockWallpaperSizeBlock.i1[1]"
		;
connectAttr "StockFlockWallpaperSizeBlock2.o" "StockFlockWallpaperSizeBlock.i1[2]"
		;
connectAttr "StockFlockWallpaperSizeBlock3.o" "StockFlockWallpaperSizeBlock.i1[3]"
		;
connectAttr "StockFlockWallpaperOutline.ocr" "StockFlockWallpaperSizeBlock0.i1";
connectAttr "StockFlockWallpaperButton.ocr" "StockFlockWallpaperSizeBlock1.i1";
connectAttr "StockFlockWallpaperLeaves.o1" "StockFlockWallpaperSizeBlock2.i1";
connectAttr "StockFlockWallpaperReed.ocr" "StockFlockWallpaperSizeBlock3.i1";
connectAttr "StockFlockWallpaperSizeBlock.o1" "StockFlockWallpaperGlueBed.v";
connectAttr "StockFlockWallpaperCutNap0.o" "StockFlockWallpaperCutNap.i1[0]";
connectAttr "StockFlockWallpaperCutNap1.o" "StockFlockWallpaperCutNap.i1[1]";
connectAttr "StockFlockWallpaperGlueBed.ocr" "StockFlockWallpaperCutNap0.i1";
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperCutNap1.i1"
		;
connectAttr "StockFlockWallpaperCutNap.o1" "StockFlockWallpaperWoolTips.c1r";
connectAttr "StockFlockWallpaperSizeBlock.o1" "StockFlockWallpaperWoolTips.c2r";
connectAttr "StockFlockWallpaperGlueBed.ocr" "StockFlockWallpaperWoolTips.b";
connectAttr "StockFlockWallpaperImpression0.o" "StockFlockWallpaperImpression.i1[0]"
		;
connectAttr "StockFlockWallpaperImpression1.o" "StockFlockWallpaperImpression.i1[1]"
		;
connectAttr "StockFlockWallpaperImpression2.o" "StockFlockWallpaperImpression.i1[2]"
		;
connectAttr "StockFlockWallpaperImpression3.o" "StockFlockWallpaperImpression.i1[3]"
		;
connectAttr "StockFlockWallpaperGlueBed.ocr" "StockFlockWallpaperImpression0.i1"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperImpression1.i1"
		;
connectAttr "StockFlockWallpaperStriation.ocr" "StockFlockWallpaperImpression2.i1"
		;
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperImpression3.i1"
		;
connectAttr "StockFlockWallpaperContact0.o" "StockFlockWallpaperContact.i1[0]";
connectAttr "StockFlockWallpaperContact1.o" "StockFlockWallpaperContact.i1[1]";
connectAttr "StockFlockWallpaperContact2.o" "StockFlockWallpaperContact.i1[2]";
connectAttr "StockFlockWallpaperContact3.o" "StockFlockWallpaperContact.i1[3]";
connectAttr "StockFlockWallpaperWoolTips.opr" "StockFlockWallpaperContact0.i1";
connectAttr "StockFlockWallpaperStriation.ocr" "StockFlockWallpaperContact1.i1";
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperContact2.i1"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperContact3.i1";
connectAttr "StockFlockWallpaperSizing0.o" "StockFlockWallpaperSizing.i1[0]";
connectAttr "StockFlockWallpaperSizing1.o" "StockFlockWallpaperSizing.i1[1]";
connectAttr "StockFlockWallpaperSizing2.o" "StockFlockWallpaperSizing.i1[2]";
connectAttr "StockFlockWallpaperSizing3.o" "StockFlockWallpaperSizing.i1[3]";
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperSizing0.i1"
		;
connectAttr "StockFlockWallpaperCombDirection.opr" "StockFlockWallpaperSizing1.i1"
		;
connectAttr "StockFlockWallpaperFormation.ocr" "StockFlockWallpaperSizing2.i1";
connectAttr "StockFlockWallpaperStriation.ocr" "StockFlockWallpaperSizing3.i1";
connectAttr "StockFlockWallpaperImpression.o1" "StockFlockWallpaperPigment.v";
connectAttr "StockFlockWallpaperSizing.o1" "StockFlockWallpaperScatter.v";
connectAttr "StockFlockWallpaperContact.o1" "StockFlockWallpaperSection.v";
connectAttr "StockFlockWallpaperSection.ocr" "StockFlockWallpaperStrike.bv";
connectAttr "StockFlockWallpaperPigment.oc" "StockFlockWallpaper.base_color";
connectAttr "StockFlockWallpaperScatter.ocr" "StockFlockWallpaper.specular_roughness"
		;
connectAttr "StockFlockWallpaperStrike.o" "StockFlockWallpaper.n";
connectAttr "StockFlockWallpaper.out" "StockFlockWallpaperSG.ss";
connectAttr "StockFlockWallpaperBenchShape.iog" "StockFlockWallpaperSG.dsm" -na;
connectAttr "StockFlockWallpaperSG.msg" "materialInfo1.sg";
connectAttr "StockFlockWallpaper.widthCm" "polyPlane1.w";
connectAttr "StockFlockWallpaper.heightCm" "polyPlane1.h";
connectAttr "polyPlane1.out" "polyMoveVertex1.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex1.mp";
connectAttr "polyMoveVertex1.out" "polyMoveVertex2.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex2.mp";
connectAttr "polyMoveVertex2.out" "polyMoveVertex3.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex3.mp";
connectAttr "polyMoveVertex3.out" "polyMoveVertex4.ip";
connectAttr "StockFlockWallpaperBenchShape.wm" "polyMoveVertex4.mp";
connectAttr "StockFlockWallpaperSection.ocr" "StockFlockWallpaperReading.i1x";
connectAttr "StockFlockWallpaperScatter.ocr" "StockFlockWallpaperReading.i1y";
connectAttr "StockPrintedWallpaperFormationChart.o" "StockPrintedWallpaperFormation.uv"
		;
connectAttr "StockPrintedWallpaperFormationChart.ofs" "StockPrintedWallpaperFormation.fs"
		;
connectAttr "StockPrintedWallpaperStriationChart.o" "StockPrintedWallpaperStriation.uv"
		;
connectAttr "StockPrintedWallpaperStriationChart.ofs" "StockPrintedWallpaperStriation.fs"
		;
connectAttr "StockPrintedWallpaperFibreTipsChart.o" "StockPrintedWallpaperFibreTips.uv"
		;
connectAttr "StockPrintedWallpaperFibreTipsChart.ofs" "StockPrintedWallpaperFibreTips.fs"
		;
connectAttr "StockPrintedWallpaperFeltSideChart.o" "StockPrintedWallpaperFeltSide.uv"
		;
connectAttr "StockPrintedWallpaperFeltSideChart.ofs" "StockPrintedWallpaperFeltSide.fs"
		;
connectAttr "StockPrintedWallpaperFeltSide.ocr" "StockPrintedWallpaperFibreEnds.v"
		;
connectAttr "StockPrintedWallpaperShortFibre0.o" "StockPrintedWallpaperShortFibre.i1[0]"
		;
connectAttr "StockPrintedWallpaperShortFibre1.o" "StockPrintedWallpaperShortFibre.i1[1]"
		;
connectAttr "StockPrintedWallpaperShortFibre2.o" "StockPrintedWallpaperShortFibre.i1[2]"
		;
connectAttr "StockPrintedWallpaperFibreTips.ocr" "StockPrintedWallpaperShortFibre0.i1"
		;
connectAttr "StockPrintedWallpaperFibreEnds.ocr" "StockPrintedWallpaperShortFibre1.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperShortFibre2.i1"
		;
connectAttr "StockPrintedWallpaperOutlineSpacing.o" "StockPrintedWallpaperOutline.uv"
		;
connectAttr "StockPrintedWallpaperOutlineSpacing.ofs" "StockPrintedWallpaperOutline.fs"
		;
connectAttr "StockPrintedWallpaperButtonSpacing.o" "StockPrintedWallpaperButton.uv"
		;
connectAttr "StockPrintedWallpaperButtonSpacing.ofs" "StockPrintedWallpaperButton.fs"
		;
connectAttr "StockPrintedWallpaperPetalSpacing.o" "StockPrintedWallpaperPetal.uv"
		;
connectAttr "StockPrintedWallpaperPetalSpacing.ofs" "StockPrintedWallpaperPetal.fs"
		;
connectAttr "StockPrintedWallpaperBudSpacing.o" "StockPrintedWallpaperBud.uv";
connectAttr "StockPrintedWallpaperBudSpacing.ofs" "StockPrintedWallpaperBud.fs";
connectAttr "StockPrintedWallpaperLeaves0.o" "StockPrintedWallpaperLeaves.i1[0]"
		;
connectAttr "StockPrintedWallpaperLeaves1.o" "StockPrintedWallpaperLeaves.i1[1]"
		;
connectAttr "StockPrintedWallpaperPetal.ocr" "StockPrintedWallpaperLeaves0.i1";
connectAttr "StockPrintedWallpaperBud.ocr" "StockPrintedWallpaperLeaves1.i1";
connectAttr "StockPrintedWallpaperReedSpacing.o" "StockPrintedWallpaperReed.uv";
connectAttr "StockPrintedWallpaperReedSpacing.ofs" "StockPrintedWallpaperReed.fs"
		;
connectAttr "StockPrintedWallpaperThirdPetalSpacing.o" "StockPrintedWallpaperThirdPetal.uv"
		;
connectAttr "StockPrintedWallpaperThirdPetalSpacing.ofs" "StockPrintedWallpaperThirdPetal.fs"
		;
connectAttr "StockPrintedWallpaperDrawing0.o" "StockPrintedWallpaperDrawing.i1[0]"
		;
connectAttr "StockPrintedWallpaperDrawing1.o" "StockPrintedWallpaperDrawing.i1[1]"
		;
connectAttr "StockPrintedWallpaperDrawing2.o" "StockPrintedWallpaperDrawing.i1[2]"
		;
connectAttr "StockPrintedWallpaperDrawing3.o" "StockPrintedWallpaperDrawing.i1[3]"
		;
connectAttr "StockPrintedWallpaperLeaves.o1" "StockPrintedWallpaperDrawing0.i1";
connectAttr "StockPrintedWallpaperThirdPetal.ocr" "StockPrintedWallpaperDrawing1.i1"
		;
connectAttr "StockPrintedWallpaperButton.ocr" "StockPrintedWallpaperDrawing2.i1"
		;
connectAttr "StockPrintedWallpaperReed.ocr" "StockPrintedWallpaperDrawing3.i1";
connectAttr "StockPrintedWallpaperDrawing.o1" "StockPrintedWallpaperGroundBlock.v"
		;
connectAttr "StockPrintedWallpaperOutline.ocr" "StockPrintedWallpaperKeyBlock.v"
		;
connectAttr "StockPrintedWallpaperKeyBlock.ocr" "StockPrintedWallpaperKeyColour.c1r"
		;
connectAttr "StockPrintedWallpaperGroundBlock.ocr" "StockPrintedWallpaperKeyColour.c2r"
		;
connectAttr "StockPrintedWallpaperOutline.ocr" "StockPrintedWallpaperKeyColour.b"
		;
connectAttr "StockPrintedWallpaperInkFilm0.o" "StockPrintedWallpaperInkFilm.i1[0]"
		;
connectAttr "StockPrintedWallpaperInkFilm1.o" "StockPrintedWallpaperInkFilm.i1[1]"
		;
connectAttr "StockPrintedWallpaperDrawing.o1" "StockPrintedWallpaperInkFilm0.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperInkFilm1.i1"
		;
connectAttr "StockPrintedWallpaperImpression0.o" "StockPrintedWallpaperImpression.i1[0]"
		;
connectAttr "StockPrintedWallpaperImpression1.o" "StockPrintedWallpaperImpression.i1[1]"
		;
connectAttr "StockPrintedWallpaperImpression2.o" "StockPrintedWallpaperImpression.i1[2]"
		;
connectAttr "StockPrintedWallpaperImpression3.o" "StockPrintedWallpaperImpression.i1[3]"
		;
connectAttr "StockPrintedWallpaperKeyColour.opr" "StockPrintedWallpaperImpression0.i1"
		;
connectAttr "StockPrintedWallpaperFormation.ocr" "StockPrintedWallpaperImpression1.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperImpression2.i1"
		;
connectAttr "StockPrintedWallpaperShortFibre.o1" "StockPrintedWallpaperImpression3.i1"
		;
connectAttr "StockPrintedWallpaperContact0.o" "StockPrintedWallpaperContact.i1[0]"
		;
connectAttr "StockPrintedWallpaperContact1.o" "StockPrintedWallpaperContact.i1[1]"
		;
connectAttr "StockPrintedWallpaperContact2.o" "StockPrintedWallpaperContact.i1[2]"
		;
connectAttr "StockPrintedWallpaperContact3.o" "StockPrintedWallpaperContact.i1[3]"
		;
connectAttr "StockPrintedWallpaperInkFilm.o1" "StockPrintedWallpaperContact0.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperContact1.i1"
		;
connectAttr "StockPrintedWallpaperShortFibre.o1" "StockPrintedWallpaperContact2.i1"
		;
connectAttr "StockPrintedWallpaperFormation.ocr" "StockPrintedWallpaperContact3.i1"
		;
connectAttr "StockPrintedWallpaperSizing0.o" "StockPrintedWallpaperSizing.i1[0]"
		;
connectAttr "StockPrintedWallpaperSizing1.o" "StockPrintedWallpaperSizing.i1[1]"
		;
connectAttr "StockPrintedWallpaperSizing2.o" "StockPrintedWallpaperSizing.i1[2]"
		;
connectAttr "StockPrintedWallpaperSizing3.o" "StockPrintedWallpaperSizing.i1[3]"
		;
connectAttr "StockPrintedWallpaperGroundBlock.ocr" "StockPrintedWallpaperSizing0.i1"
		;
connectAttr "StockPrintedWallpaperShortFibre.o1" "StockPrintedWallpaperSizing1.i1"
		;
connectAttr "StockPrintedWallpaperFormation.ocr" "StockPrintedWallpaperSizing2.i1"
		;
connectAttr "StockPrintedWallpaperStriation.ocr" "StockPrintedWallpaperSizing3.i1"
		;
connectAttr "StockPrintedWallpaperImpression.o1" "StockPrintedWallpaperPigment.v"
		;
connectAttr "StockPrintedWallpaperSizing.o1" "StockPrintedWallpaperScatter.v";
connectAttr "StockPrintedWallpaperContact.o1" "StockPrintedWallpaperSection.v";
connectAttr "StockPrintedWallpaperSection.ocr" "StockPrintedWallpaperStrike.bv";
connectAttr "StockPrintedWallpaperPigment.oc" "StockPrintedWallpaper.base_color"
		;
connectAttr "StockPrintedWallpaperScatter.ocr" "StockPrintedWallpaper.specular_roughness"
		;
connectAttr "StockPrintedWallpaperStrike.o" "StockPrintedWallpaper.n";
connectAttr "StockPrintedWallpaper.out" "StockPrintedWallpaperSG.ss";
connectAttr "StockPrintedWallpaperBenchShape.iog" "StockPrintedWallpaperSG.dsm" 
		-na;
connectAttr "StockPrintedWallpaperSG.msg" "materialInfo2.sg";
connectAttr "StockPrintedWallpaper.widthCm" "polyPlane2.w";
connectAttr "StockPrintedWallpaper.heightCm" "polyPlane2.h";
connectAttr "polyPlane2.out" "polyMoveVertex5.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex5.mp";
connectAttr "polyMoveVertex5.out" "polyMoveVertex6.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex6.mp";
connectAttr "polyMoveVertex6.out" "polyMoveVertex7.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex7.mp";
connectAttr "polyMoveVertex7.out" "polyMoveVertex8.ip";
connectAttr "StockPrintedWallpaperBenchShape.wm" "polyMoveVertex8.mp";
connectAttr "StockPrintedWallpaperSection.ocr" "StockPrintedWallpaperReading.i1x"
		;
connectAttr "StockPrintedWallpaperScatter.ocr" "StockPrintedWallpaperReading.i1y"
		;
connectAttr "StockEmbossedPaperFormationChart.o" "StockEmbossedPaperFormation.uv"
		;
connectAttr "StockEmbossedPaperFormationChart.ofs" "StockEmbossedPaperFormation.fs"
		;
connectAttr "StockEmbossedPaperStriationChart.o" "StockEmbossedPaperStriation.uv"
		;
connectAttr "StockEmbossedPaperStriationChart.ofs" "StockEmbossedPaperStriation.fs"
		;
connectAttr "StockEmbossedPaperFibreTipsChart.o" "StockEmbossedPaperFibreTips.uv"
		;
connectAttr "StockEmbossedPaperFibreTipsChart.ofs" "StockEmbossedPaperFibreTips.fs"
		;
connectAttr "StockEmbossedPaperFeltSideChart.o" "StockEmbossedPaperFeltSide.uv";
connectAttr "StockEmbossedPaperFeltSideChart.ofs" "StockEmbossedPaperFeltSide.fs"
		;
connectAttr "StockEmbossedPaperFeltSide.ocr" "StockEmbossedPaperFibreEnds.v";
connectAttr "StockEmbossedPaperShortFibre0.o" "StockEmbossedPaperShortFibre.i1[0]"
		;
connectAttr "StockEmbossedPaperShortFibre1.o" "StockEmbossedPaperShortFibre.i1[1]"
		;
connectAttr "StockEmbossedPaperShortFibre2.o" "StockEmbossedPaperShortFibre.i1[2]"
		;
connectAttr "StockEmbossedPaperFibreTips.ocr" "StockEmbossedPaperShortFibre0.i1"
		;
connectAttr "StockEmbossedPaperFibreEnds.ocr" "StockEmbossedPaperShortFibre1.i1"
		;
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperShortFibre2.i1"
		;
connectAttr "StockEmbossedPaperOutlineSpacing.o" "StockEmbossedPaperOutline.uv";
connectAttr "StockEmbossedPaperOutlineSpacing.ofs" "StockEmbossedPaperOutline.fs"
		;
connectAttr "StockEmbossedPaperButtonSpacing.o" "StockEmbossedPaperButton.uv";
connectAttr "StockEmbossedPaperButtonSpacing.ofs" "StockEmbossedPaperButton.fs";
connectAttr "StockEmbossedPaperPetalSpacing.o" "StockEmbossedPaperPetal.uv";
connectAttr "StockEmbossedPaperPetalSpacing.ofs" "StockEmbossedPaperPetal.fs";
connectAttr "StockEmbossedPaperBudSpacing.o" "StockEmbossedPaperBud.uv";
connectAttr "StockEmbossedPaperBudSpacing.ofs" "StockEmbossedPaperBud.fs";
connectAttr "StockEmbossedPaperLeaves0.o" "StockEmbossedPaperLeaves.i1[0]";
connectAttr "StockEmbossedPaperLeaves1.o" "StockEmbossedPaperLeaves.i1[1]";
connectAttr "StockEmbossedPaperPetal.ocr" "StockEmbossedPaperLeaves0.i1";
connectAttr "StockEmbossedPaperBud.ocr" "StockEmbossedPaperLeaves1.i1";
connectAttr "StockEmbossedPaperReedSpacing.o" "StockEmbossedPaperReed.uv";
connectAttr "StockEmbossedPaperReedSpacing.ofs" "StockEmbossedPaperReed.fs";
connectAttr "StockEmbossedPaperPress0.o" "StockEmbossedPaperPress.i1[0]";
connectAttr "StockEmbossedPaperPress1.o" "StockEmbossedPaperPress.i1[1]";
connectAttr "StockEmbossedPaperPress2.o" "StockEmbossedPaperPress.i1[2]";
connectAttr "StockEmbossedPaperButton.ocr" "StockEmbossedPaperPress0.i1";
connectAttr "StockEmbossedPaperOutline.ocr" "StockEmbossedPaperPress1.i1";
connectAttr "StockEmbossedPaperLeaves.o1" "StockEmbossedPaperPress2.i1";
connectAttr "StockEmbossedPaperImpression0.o" "StockEmbossedPaperImpression.i1[0]"
		;
connectAttr "StockEmbossedPaperImpression1.o" "StockEmbossedPaperImpression.i1[1]"
		;
connectAttr "StockEmbossedPaperImpression2.o" "StockEmbossedPaperImpression.i1[2]"
		;
connectAttr "StockEmbossedPaperImpression3.o" "StockEmbossedPaperImpression.i1[3]"
		;
connectAttr "StockEmbossedPaperOutline.ocr" "StockEmbossedPaperImpression0.i1";
connectAttr "StockEmbossedPaperFormation.ocr" "StockEmbossedPaperImpression1.i1"
		;
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperImpression2.i1"
		;
connectAttr "StockEmbossedPaperShortFibre.o1" "StockEmbossedPaperImpression3.i1"
		;
connectAttr "StockEmbossedPaperContact0.o" "StockEmbossedPaperContact.i1[0]";
connectAttr "StockEmbossedPaperContact1.o" "StockEmbossedPaperContact.i1[1]";
connectAttr "StockEmbossedPaperContact2.o" "StockEmbossedPaperContact.i1[2]";
connectAttr "StockEmbossedPaperContact3.o" "StockEmbossedPaperContact.i1[3]";
connectAttr "StockEmbossedPaperPress.o1" "StockEmbossedPaperContact0.i1";
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperContact1.i1";
connectAttr "StockEmbossedPaperShortFibre.o1" "StockEmbossedPaperContact2.i1";
connectAttr "StockEmbossedPaperFormation.ocr" "StockEmbossedPaperContact3.i1";
connectAttr "StockEmbossedPaperSizing0.o" "StockEmbossedPaperSizing.i1[0]";
connectAttr "StockEmbossedPaperSizing1.o" "StockEmbossedPaperSizing.i1[1]";
connectAttr "StockEmbossedPaperSizing2.o" "StockEmbossedPaperSizing.i1[2]";
connectAttr "StockEmbossedPaperSizing3.o" "StockEmbossedPaperSizing.i1[3]";
connectAttr "StockEmbossedPaperButton.ocr" "StockEmbossedPaperSizing0.i1";
connectAttr "StockEmbossedPaperShortFibre.o1" "StockEmbossedPaperSizing1.i1";
connectAttr "StockEmbossedPaperFormation.ocr" "StockEmbossedPaperSizing2.i1";
connectAttr "StockEmbossedPaperStriation.ocr" "StockEmbossedPaperSizing3.i1";
connectAttr "StockEmbossedPaperImpression.o1" "StockEmbossedPaperPigment.v";
connectAttr "StockEmbossedPaperSizing.o1" "StockEmbossedPaperScatter.v";
connectAttr "StockEmbossedPaperContact.o1" "StockEmbossedPaperSection.v";
connectAttr "StockEmbossedPaperSection.ocr" "StockEmbossedPaperStrike.bv";
connectAttr "StockEmbossedPaperPigment.oc" "StockEmbossedPaper.base_color";
connectAttr "StockEmbossedPaperScatter.ocr" "StockEmbossedPaper.specular_roughness"
		;
connectAttr "StockEmbossedPaperStrike.o" "StockEmbossedPaper.n";
connectAttr "StockEmbossedPaper.out" "StockEmbossedPaperSG.ss";
connectAttr "StockEmbossedPaperBenchShape.iog" "StockEmbossedPaperSG.dsm" -na;
connectAttr "StockEmbossedPaperSG.msg" "materialInfo3.sg";
connectAttr "StockEmbossedPaper.widthCm" "polyPlane3.w";
connectAttr "StockEmbossedPaper.heightCm" "polyPlane3.h";
connectAttr "polyPlane3.out" "polyMoveVertex9.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex9.mp";
connectAttr "polyMoveVertex9.out" "polyMoveVertex10.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex10.mp";
connectAttr "polyMoveVertex10.out" "polyMoveVertex11.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex11.mp";
connectAttr "polyMoveVertex11.out" "polyMoveVertex12.ip";
connectAttr "StockEmbossedPaperBenchShape.wm" "polyMoveVertex12.mp";
connectAttr "StockEmbossedPaperSection.ocr" "StockEmbossedPaperReading.i1x";
connectAttr "StockEmbossedPaperScatter.ocr" "StockEmbossedPaperReading.i1y";
connectAttr "StockLincrustaFormationChart.o" "StockLincrustaFormation.uv";
connectAttr "StockLincrustaFormationChart.ofs" "StockLincrustaFormation.fs";
connectAttr "StockLincrustaStriationChart.o" "StockLincrustaStriation.uv";
connectAttr "StockLincrustaStriationChart.ofs" "StockLincrustaStriation.fs";
connectAttr "StockLincrustaFibreTipsChart.o" "StockLincrustaFibreTips.uv";
connectAttr "StockLincrustaFibreTipsChart.ofs" "StockLincrustaFibreTips.fs";
connectAttr "StockLincrustaCrushedDustChart.o" "StockLincrustaCrushedDust.uv";
connectAttr "StockLincrustaCrushedDustChart.ofs" "StockLincrustaCrushedDust.fs";
connectAttr "StockLincrustaCrushedDust.ocr" "StockLincrustaMineralEdges.v";
connectAttr "StockLincrustaMineralEdges.ocr" "StockLincrustaFines.c1r";
connectAttr "StockLincrustaFibreTips.ocr" "StockLincrustaFines.c2r";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaFines.b";
connectAttr "StockLincrustaOutlineSpacing.o" "StockLincrustaOutline.uv";
connectAttr "StockLincrustaOutlineSpacing.ofs" "StockLincrustaOutline.fs";
connectAttr "StockLincrustaButtonSpacing.o" "StockLincrustaButton.uv";
connectAttr "StockLincrustaButtonSpacing.ofs" "StockLincrustaButton.fs";
connectAttr "StockLincrustaPetalSpacing.o" "StockLincrustaPetal.uv";
connectAttr "StockLincrustaPetalSpacing.ofs" "StockLincrustaPetal.fs";
connectAttr "StockLincrustaBudSpacing.o" "StockLincrustaBud.uv";
connectAttr "StockLincrustaBudSpacing.ofs" "StockLincrustaBud.fs";
connectAttr "StockLincrustaLeaves0.o" "StockLincrustaLeaves.i1[0]";
connectAttr "StockLincrustaLeaves1.o" "StockLincrustaLeaves.i1[1]";
connectAttr "StockLincrustaPetal.ocr" "StockLincrustaLeaves0.i1";
connectAttr "StockLincrustaBud.ocr" "StockLincrustaLeaves1.i1";
connectAttr "StockLincrustaReedSpacing.o" "StockLincrustaReed.uv";
connectAttr "StockLincrustaReedSpacing.ofs" "StockLincrustaReed.fs";
connectAttr "StockLincrustaSouthSpacing.o" "StockLincrustaSouth.uv";
connectAttr "StockLincrustaSouthSpacing.ofs" "StockLincrustaSouth.fs";
connectAttr "StockLincrustaNorthSpacing.o" "StockLincrustaNorth.uv";
connectAttr "StockLincrustaNorthSpacing.ofs" "StockLincrustaNorth.fs";
connectAttr "StockLincrustaQuatrefoil0.o" "StockLincrustaQuatrefoil.i1[0]";
connectAttr "StockLincrustaQuatrefoil1.o" "StockLincrustaQuatrefoil.i1[1]";
connectAttr "StockLincrustaQuatrefoil2.o" "StockLincrustaQuatrefoil.i1[2]";
connectAttr "StockLincrustaLeaves.o1" "StockLincrustaQuatrefoil0.i1";
connectAttr "StockLincrustaNorth.ocr" "StockLincrustaQuatrefoil1.i1";
connectAttr "StockLincrustaSouth.ocr" "StockLincrustaQuatrefoil2.i1";
connectAttr "StockLincrustaRaisedPanel0.o" "StockLincrustaRaisedPanel.i1[0]";
connectAttr "StockLincrustaRaisedPanel1.o" "StockLincrustaRaisedPanel.i1[1]";
connectAttr "StockLincrustaRaisedPanel2.o" "StockLincrustaRaisedPanel.i1[2]";
connectAttr "StockLincrustaRaisedPanel3.o" "StockLincrustaRaisedPanel.i1[3]";
connectAttr "StockLincrustaOutline.ocr" "StockLincrustaRaisedPanel0.i1";
connectAttr "StockLincrustaQuatrefoil.o1" "StockLincrustaRaisedPanel1.i1";
connectAttr "StockLincrustaButton.ocr" "StockLincrustaRaisedPanel2.i1";
connectAttr "StockLincrustaReed.ocr" "StockLincrustaRaisedPanel3.i1";
connectAttr "StockLincrustaGlaze0.o" "StockLincrustaGlaze.i1[0]";
connectAttr "StockLincrustaGlaze1.o" "StockLincrustaGlaze.i1[1]";
connectAttr "StockLincrustaReed.ocr" "StockLincrustaGlaze0.i1";
connectAttr "StockLincrustaRaisedPanel.o1" "StockLincrustaGlaze1.i1";
connectAttr "StockLincrustaRaisedPanel.o1" "StockLincrustaRelief.v";
connectAttr "StockLincrustaImpression0.o" "StockLincrustaImpression.i1[0]";
connectAttr "StockLincrustaImpression1.o" "StockLincrustaImpression.i1[1]";
connectAttr "StockLincrustaImpression2.o" "StockLincrustaImpression.i1[2]";
connectAttr "StockLincrustaImpression3.o" "StockLincrustaImpression.i1[3]";
connectAttr "StockLincrustaGlaze.o1" "StockLincrustaImpression0.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaImpression1.i1";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaImpression2.i1";
connectAttr "StockLincrustaFines.opr" "StockLincrustaImpression3.i1";
connectAttr "StockLincrustaContact0.o" "StockLincrustaContact.i1[0]";
connectAttr "StockLincrustaContact1.o" "StockLincrustaContact.i1[1]";
connectAttr "StockLincrustaContact2.o" "StockLincrustaContact.i1[2]";
connectAttr "StockLincrustaContact3.o" "StockLincrustaContact.i1[3]";
connectAttr "StockLincrustaRelief.ocr" "StockLincrustaContact0.i1";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaContact1.i1";
connectAttr "StockLincrustaFines.opr" "StockLincrustaContact2.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaContact3.i1";
connectAttr "StockLincrustaSizing0.o" "StockLincrustaSizing.i1[0]";
connectAttr "StockLincrustaSizing1.o" "StockLincrustaSizing.i1[1]";
connectAttr "StockLincrustaSizing2.o" "StockLincrustaSizing.i1[2]";
connectAttr "StockLincrustaSizing3.o" "StockLincrustaSizing.i1[3]";
connectAttr "StockLincrustaOutline.ocr" "StockLincrustaSizing0.i1";
connectAttr "StockLincrustaFines.opr" "StockLincrustaSizing1.i1";
connectAttr "StockLincrustaFormation.ocr" "StockLincrustaSizing2.i1";
connectAttr "StockLincrustaStriation.ocr" "StockLincrustaSizing3.i1";
connectAttr "StockLincrustaImpression.o1" "StockLincrustaPigment.v";
connectAttr "StockLincrustaSizing.o1" "StockLincrustaScatter.v";
connectAttr "StockLincrustaContact.o1" "StockLincrustaSection.v";
connectAttr "StockLincrustaSection.ocr" "StockLincrustaStrike.bv";
connectAttr "StockLincrustaPigment.oc" "StockLincrusta.base_color";
connectAttr "StockLincrustaScatter.ocr" "StockLincrusta.specular_roughness";
connectAttr "StockLincrustaStrike.o" "StockLincrusta.n";
connectAttr "StockLincrusta.out" "StockLincrustaSG.ss";
connectAttr "StockLincrustaBenchShape.iog" "StockLincrustaSG.dsm" -na;
connectAttr "StockLincrustaSG.msg" "materialInfo4.sg";
connectAttr "StockLincrusta.widthCm" "polyPlane4.w";
connectAttr "StockLincrusta.heightCm" "polyPlane4.h";
connectAttr "polyPlane4.out" "polyMoveVertex13.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex13.mp";
connectAttr "polyMoveVertex13.out" "polyMoveVertex14.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex14.mp";
connectAttr "polyMoveVertex14.out" "polyMoveVertex15.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex15.mp";
connectAttr "polyMoveVertex15.out" "polyMoveVertex16.ip";
connectAttr "StockLincrustaBenchShape.wm" "polyMoveVertex16.mp";
connectAttr "StockLincrustaSection.ocr" "StockLincrustaReading.i1x";
connectAttr "StockLincrustaScatter.ocr" "StockLincrustaReading.i1y";
connectAttr "StockPaintedFloorclothFormationChart.o" "StockPaintedFloorclothFormation.uv"
		;
connectAttr "StockPaintedFloorclothFormationChart.ofs" "StockPaintedFloorclothFormation.fs"
		;
connectAttr "StockPaintedFloorclothStriationChart.o" "StockPaintedFloorclothStriation.uv"
		;
connectAttr "StockPaintedFloorclothStriationChart.ofs" "StockPaintedFloorclothStriation.fs"
		;
connectAttr "StockPaintedFloorclothFibreTipsChart.o" "StockPaintedFloorclothFibreTips.uv"
		;
connectAttr "StockPaintedFloorclothFibreTipsChart.ofs" "StockPaintedFloorclothFibreTips.fs"
		;
connectAttr "StockPaintedFloorclothLoomEndSpacing.o" "StockPaintedFloorclothLoomEnd.uv"
		;
connectAttr "StockPaintedFloorclothLoomEndSpacing.ofs" "StockPaintedFloorclothLoomEnd.fs"
		;
connectAttr "StockPaintedFloorclothLoomPickSpacing.o" "StockPaintedFloorclothLoomPick.uv"
		;
connectAttr "StockPaintedFloorclothLoomPickSpacing.ofs" "StockPaintedFloorclothLoomPick.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift0Spacing.o" "StockPaintedFloorclothTwillLift0.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift0Spacing.ofs" "StockPaintedFloorclothTwillLift0.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift1Spacing.o" "StockPaintedFloorclothTwillLift1.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift1Spacing.ofs" "StockPaintedFloorclothTwillLift1.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift2Spacing.o" "StockPaintedFloorclothTwillLift2.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift2Spacing.ofs" "StockPaintedFloorclothTwillLift2.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift3Spacing.o" "StockPaintedFloorclothTwillLift3.uv"
		;
connectAttr "StockPaintedFloorclothTwillLift3Spacing.ofs" "StockPaintedFloorclothTwillLift3.fs"
		;
connectAttr "StockPaintedFloorclothTwillShuttleSpacing.o" "StockPaintedFloorclothTwillShuttle.uv"
		;
connectAttr "StockPaintedFloorclothTwillShuttleSpacing.ofs" "StockPaintedFloorclothTwillShuttle.fs"
		;
connectAttr "StockPaintedFloorclothTwillLift0.oc" "StockPaintedFloorclothTwillShuttle.cel[0].ec"
		;
connectAttr "StockPaintedFloorclothTwillLift1.oc" "StockPaintedFloorclothTwillShuttle.cel[1].ec"
		;
connectAttr "StockPaintedFloorclothTwillLift2.oc" "StockPaintedFloorclothTwillShuttle.cel[2].ec"
		;
connectAttr "StockPaintedFloorclothTwillLift3.oc" "StockPaintedFloorclothTwillShuttle.cel[3].ec"
		;
connectAttr "StockPaintedFloorclothLoomEnd.ocr" "StockPaintedFloorclothFloat.c1r"
		;
connectAttr "StockPaintedFloorclothLoomPick.ocr" "StockPaintedFloorclothFloat.c2r"
		;
connectAttr "StockPaintedFloorclothTwillShuttle.ocr" "StockPaintedFloorclothFloat.b"
		;
connectAttr "StockPaintedFloorclothThread0.o" "StockPaintedFloorclothThread.i1[0]"
		;
connectAttr "StockPaintedFloorclothThread1.o" "StockPaintedFloorclothThread.i1[1]"
		;
connectAttr "StockPaintedFloorclothFloat.opr" "StockPaintedFloorclothThread0.i1"
		;
connectAttr "StockPaintedFloorclothFibreTips.ocr" "StockPaintedFloorclothThread1.i1"
		;
connectAttr "StockPaintedFloorclothMosaicSpacing.o" "StockPaintedFloorclothMosaic.uv"
		;
connectAttr "StockPaintedFloorclothMosaicSpacing.ofs" "StockPaintedFloorclothMosaic.fs"
		;
connectAttr "StockPaintedFloorclothToolSpacing.o" "StockPaintedFloorclothTool.uv"
		;
connectAttr "StockPaintedFloorclothToolSpacing.ofs" "StockPaintedFloorclothTool.fs"
		;
connectAttr "StockPaintedFloorclothInsertSpacing.o" "StockPaintedFloorclothInsert.uv"
		;
connectAttr "StockPaintedFloorclothInsertSpacing.ofs" "StockPaintedFloorclothInsert.fs"
		;
connectAttr "StockPaintedFloorclothBlock0.o" "StockPaintedFloorclothBlock.i1[0]"
		;
connectAttr "StockPaintedFloorclothBlock1.o" "StockPaintedFloorclothBlock.i1[1]"
		;
connectAttr "StockPaintedFloorclothBlock2.o" "StockPaintedFloorclothBlock.i1[2]"
		;
connectAttr "StockPaintedFloorclothTool.ocr" "StockPaintedFloorclothBlock0.i1";
connectAttr "StockPaintedFloorclothMosaic.ocr" "StockPaintedFloorclothBlock1.i1"
		;
connectAttr "StockPaintedFloorclothInsert.ocr" "StockPaintedFloorclothBlock2.i1"
		;
connectAttr "StockPaintedFloorclothBlock.o1" "StockPaintedFloorclothBorder.v";
connectAttr "StockPaintedFloorclothCanvas0.o" "StockPaintedFloorclothCanvas.i1[0]"
		;
connectAttr "StockPaintedFloorclothCanvas1.o" "StockPaintedFloorclothCanvas.i1[1]"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothCanvas0.i1"
		;
connectAttr "StockPaintedFloorclothBlock.o1" "StockPaintedFloorclothCanvas1.i1";
connectAttr "StockPaintedFloorclothImpression0.o" "StockPaintedFloorclothImpression.i1[0]"
		;
connectAttr "StockPaintedFloorclothImpression1.o" "StockPaintedFloorclothImpression.i1[1]"
		;
connectAttr "StockPaintedFloorclothImpression2.o" "StockPaintedFloorclothImpression.i1[2]"
		;
connectAttr "StockPaintedFloorclothImpression3.o" "StockPaintedFloorclothImpression.i1[3]"
		;
connectAttr "StockPaintedFloorclothBorder.ocr" "StockPaintedFloorclothImpression0.i1"
		;
connectAttr "StockPaintedFloorclothFormation.ocr" "StockPaintedFloorclothImpression1.i1"
		;
connectAttr "StockPaintedFloorclothStriation.ocr" "StockPaintedFloorclothImpression2.i1"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothImpression3.i1"
		;
connectAttr "StockPaintedFloorclothContact0.o" "StockPaintedFloorclothContact.i1[0]"
		;
connectAttr "StockPaintedFloorclothContact1.o" "StockPaintedFloorclothContact.i1[1]"
		;
connectAttr "StockPaintedFloorclothContact2.o" "StockPaintedFloorclothContact.i1[2]"
		;
connectAttr "StockPaintedFloorclothContact3.o" "StockPaintedFloorclothContact.i1[3]"
		;
connectAttr "StockPaintedFloorclothCanvas.o1" "StockPaintedFloorclothContact0.i1"
		;
connectAttr "StockPaintedFloorclothStriation.ocr" "StockPaintedFloorclothContact1.i1"
		;
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothContact2.i1"
		;
connectAttr "StockPaintedFloorclothFormation.ocr" "StockPaintedFloorclothContact3.i1"
		;
connectAttr "StockPaintedFloorclothSizing0.o" "StockPaintedFloorclothSizing.i1[0]"
		;
connectAttr "StockPaintedFloorclothSizing1.o" "StockPaintedFloorclothSizing.i1[1]"
		;
connectAttr "StockPaintedFloorclothSizing2.o" "StockPaintedFloorclothSizing.i1[2]"
		;
connectAttr "StockPaintedFloorclothSizing3.o" "StockPaintedFloorclothSizing.i1[3]"
		;
connectAttr "StockPaintedFloorclothTool.ocr" "StockPaintedFloorclothSizing0.i1";
connectAttr "StockPaintedFloorclothThread.o1" "StockPaintedFloorclothSizing1.i1"
		;
connectAttr "StockPaintedFloorclothFormation.ocr" "StockPaintedFloorclothSizing2.i1"
		;
connectAttr "StockPaintedFloorclothStriation.ocr" "StockPaintedFloorclothSizing3.i1"
		;
connectAttr "StockPaintedFloorclothImpression.o1" "StockPaintedFloorclothPigment.v"
		;
connectAttr "StockPaintedFloorclothSizing.o1" "StockPaintedFloorclothScatter.v";
connectAttr "StockPaintedFloorclothContact.o1" "StockPaintedFloorclothSection.v"
		;
connectAttr "StockPaintedFloorclothSection.ocr" "StockPaintedFloorclothStrike.bv"
		;
connectAttr "StockPaintedFloorclothPigment.oc" "StockPaintedFloorcloth.base_color"
		;
connectAttr "StockPaintedFloorclothScatter.ocr" "StockPaintedFloorcloth.specular_roughness"
		;
connectAttr "StockPaintedFloorclothStrike.o" "StockPaintedFloorcloth.n";
connectAttr "StockPaintedFloorcloth.out" "StockPaintedFloorclothSG.ss";
connectAttr "StockPaintedFloorclothBenchShape.iog" "StockPaintedFloorclothSG.dsm"
		 -na;
connectAttr "StockPaintedFloorclothSG.msg" "materialInfo5.sg";
connectAttr "StockPaintedFloorcloth.widthCm" "polyPlane5.w";
connectAttr "StockPaintedFloorcloth.heightCm" "polyPlane5.h";
connectAttr "polyPlane5.out" "polyMoveVertex17.ip";
connectAttr "StockPaintedFloorclothBenchShape.wm" "polyMoveVertex17.mp";
connectAttr "polyMoveVertex17.out" "polyMoveVertex18.ip";
connectAttr "StockPaintedFloorclothBenchShape.wm" "polyMoveVertex18.mp";
connectAttr "StockPaintedFloorclothSection.ocr" "StockPaintedFloorclothReading.i1x"
		;
connectAttr "StockPaintedFloorclothScatter.ocr" "StockPaintedFloorclothReading.i1y"
		;
connectAttr "StockKamptuliconFormationChart.o" "StockKamptuliconFormation.uv";
connectAttr "StockKamptuliconFormationChart.ofs" "StockKamptuliconFormation.fs";
connectAttr "StockKamptuliconStriationChart.o" "StockKamptuliconStriation.uv";
connectAttr "StockKamptuliconStriationChart.ofs" "StockKamptuliconStriation.fs";
connectAttr "StockKamptuliconFibreTipsChart.o" "StockKamptuliconFibreTips.uv";
connectAttr "StockKamptuliconFibreTipsChart.ofs" "StockKamptuliconFibreTips.fs";
connectAttr "StockKamptuliconCrushedDustChart.o" "StockKamptuliconCrushedDust.uv"
		;
connectAttr "StockKamptuliconCrushedDustChart.ofs" "StockKamptuliconCrushedDust.fs"
		;
connectAttr "StockKamptuliconCrushedDust.ocr" "StockKamptuliconMineralEdges.v";
connectAttr "StockKamptuliconMineralEdges.ocr" "StockKamptuliconFines.c1r";
connectAttr "StockKamptuliconFibreTips.ocr" "StockKamptuliconFines.c2r";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconFines.b";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconRubber.v";
connectAttr "StockKamptuliconPressedCorkChart.o" "StockKamptuliconPressedCork.uv"
		;
connectAttr "StockKamptuliconPressedCorkChart.ofs" "StockKamptuliconPressedCork.fs"
		;
connectAttr "StockKamptuliconPressedCork.ocr" "StockKamptuliconCorkCut.v";
connectAttr "StockKamptuliconBlend0.o" "StockKamptuliconBlend.i1[0]";
connectAttr "StockKamptuliconBlend1.o" "StockKamptuliconBlend.i1[1]";
connectAttr "StockKamptuliconRubber.ocr" "StockKamptuliconBlend0.i1";
connectAttr "StockKamptuliconCorkCut.ocr" "StockKamptuliconBlend1.i1";
connectAttr "StockKamptuliconRubber.ocr" "StockKamptuliconRolledMix.c1r";
connectAttr "StockKamptuliconCorkCut.ocr" "StockKamptuliconRolledMix.c2r";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconRolledMix.b";
connectAttr "StockKamptuliconImpression0.o" "StockKamptuliconImpression.i1[0]";
connectAttr "StockKamptuliconImpression1.o" "StockKamptuliconImpression.i1[1]";
connectAttr "StockKamptuliconImpression2.o" "StockKamptuliconImpression.i1[2]";
connectAttr "StockKamptuliconImpression3.o" "StockKamptuliconImpression.i1[3]";
connectAttr "StockKamptuliconBlend.o1" "StockKamptuliconImpression0.i1";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconImpression1.i1";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconImpression2.i1";
connectAttr "StockKamptuliconFines.opr" "StockKamptuliconImpression3.i1";
connectAttr "StockKamptuliconContact0.o" "StockKamptuliconContact.i1[0]";
connectAttr "StockKamptuliconContact1.o" "StockKamptuliconContact.i1[1]";
connectAttr "StockKamptuliconContact2.o" "StockKamptuliconContact.i1[2]";
connectAttr "StockKamptuliconContact3.o" "StockKamptuliconContact.i1[3]";
connectAttr "StockKamptuliconRolledMix.opr" "StockKamptuliconContact0.i1";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconContact1.i1";
connectAttr "StockKamptuliconFines.opr" "StockKamptuliconContact2.i1";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconContact3.i1";
connectAttr "StockKamptuliconSizing0.o" "StockKamptuliconSizing.i1[0]";
connectAttr "StockKamptuliconSizing1.o" "StockKamptuliconSizing.i1[1]";
connectAttr "StockKamptuliconSizing2.o" "StockKamptuliconSizing.i1[2]";
connectAttr "StockKamptuliconSizing3.o" "StockKamptuliconSizing.i1[3]";
connectAttr "StockKamptuliconPressedCork.ocr" "StockKamptuliconSizing0.i1";
connectAttr "StockKamptuliconFines.opr" "StockKamptuliconSizing1.i1";
connectAttr "StockKamptuliconFormation.ocr" "StockKamptuliconSizing2.i1";
connectAttr "StockKamptuliconStriation.ocr" "StockKamptuliconSizing3.i1";
connectAttr "StockKamptuliconImpression.o1" "StockKamptuliconPigment.v";
connectAttr "StockKamptuliconSizing.o1" "StockKamptuliconScatter.v";
connectAttr "StockKamptuliconContact.o1" "StockKamptuliconSection.v";
connectAttr "StockKamptuliconSection.ocr" "StockKamptuliconStrike.bv";
connectAttr "StockKamptuliconPigment.oc" "StockKamptulicon.base_color";
connectAttr "StockKamptuliconScatter.ocr" "StockKamptulicon.specular_roughness";
connectAttr "StockKamptuliconStrike.o" "StockKamptulicon.n";
connectAttr "StockKamptulicon.out" "StockKamptuliconSG.ss";
connectAttr "StockKamptuliconBenchShape.iog" "StockKamptuliconSG.dsm" -na;
connectAttr "StockKamptuliconSG.msg" "materialInfo6.sg";
connectAttr "StockKamptulicon.widthCm" "polyPlane6.w";
connectAttr "StockKamptulicon.heightCm" "polyPlane6.h";
connectAttr "polyPlane6.out" "polyMoveVertex19.ip";
connectAttr "StockKamptuliconBenchShape.wm" "polyMoveVertex19.mp";
connectAttr "polyMoveVertex19.out" "polyMoveVertex20.ip";
connectAttr "StockKamptuliconBenchShape.wm" "polyMoveVertex20.mp";
connectAttr "StockKamptuliconSection.ocr" "StockKamptuliconReading.i1x";
connectAttr "StockKamptuliconScatter.ocr" "StockKamptuliconReading.i1y";
connectAttr "StockLinoleumFormationChart.o" "StockLinoleumFormation.uv";
connectAttr "StockLinoleumFormationChart.ofs" "StockLinoleumFormation.fs";
connectAttr "StockLinoleumStriationChart.o" "StockLinoleumStriation.uv";
connectAttr "StockLinoleumStriationChart.ofs" "StockLinoleumStriation.fs";
connectAttr "StockLinoleumFibreTipsChart.o" "StockLinoleumFibreTips.uv";
connectAttr "StockLinoleumFibreTipsChart.ofs" "StockLinoleumFibreTips.fs";
connectAttr "StockLinoleumCrushedDustChart.o" "StockLinoleumCrushedDust.uv";
connectAttr "StockLinoleumCrushedDustChart.ofs" "StockLinoleumCrushedDust.fs";
connectAttr "StockLinoleumCrushedDust.ocr" "StockLinoleumMineralEdges.v";
connectAttr "StockLinoleumMineralEdges.ocr" "StockLinoleumFines.c1r";
connectAttr "StockLinoleumFibreTips.ocr" "StockLinoleumFines.c2r";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumFines.b";
connectAttr "StockLinoleumCalenderChart.o" "StockLinoleumCalender.uv";
connectAttr "StockLinoleumCalenderChart.ofs" "StockLinoleumCalender.fs";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumGranulate.v";
connectAttr "StockLinoleumCalender.ocr" "StockLinoleumMarbling.c1r";
connectAttr "StockLinoleumGranulate.ocr" "StockLinoleumMarbling.c2r";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumMarbling.b";
connectAttr "StockLinoleumDrawn0.o" "StockLinoleumDrawn.i1[0]";
connectAttr "StockLinoleumDrawn1.o" "StockLinoleumDrawn.i1[1]";
connectAttr "StockLinoleumCalender.ocr" "StockLinoleumDrawn0.i1";
connectAttr "StockLinoleumGranulate.ocr" "StockLinoleumDrawn1.i1";
connectAttr "StockLinoleumImpression0.o" "StockLinoleumImpression.i1[0]";
connectAttr "StockLinoleumImpression1.o" "StockLinoleumImpression.i1[1]";
connectAttr "StockLinoleumImpression2.o" "StockLinoleumImpression.i1[2]";
connectAttr "StockLinoleumImpression3.o" "StockLinoleumImpression.i1[3]";
connectAttr "StockLinoleumMarbling.opr" "StockLinoleumImpression0.i1";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumImpression1.i1";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumImpression2.i1";
connectAttr "StockLinoleumFines.opr" "StockLinoleumImpression3.i1";
connectAttr "StockLinoleumContact0.o" "StockLinoleumContact.i1[0]";
connectAttr "StockLinoleumContact1.o" "StockLinoleumContact.i1[1]";
connectAttr "StockLinoleumContact2.o" "StockLinoleumContact.i1[2]";
connectAttr "StockLinoleumContact3.o" "StockLinoleumContact.i1[3]";
connectAttr "StockLinoleumDrawn.o1" "StockLinoleumContact0.i1";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumContact1.i1";
connectAttr "StockLinoleumFines.opr" "StockLinoleumContact2.i1";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumContact3.i1";
connectAttr "StockLinoleumSizing0.o" "StockLinoleumSizing.i1[0]";
connectAttr "StockLinoleumSizing1.o" "StockLinoleumSizing.i1[1]";
connectAttr "StockLinoleumSizing2.o" "StockLinoleumSizing.i1[2]";
connectAttr "StockLinoleumSizing3.o" "StockLinoleumSizing.i1[3]";
connectAttr "StockLinoleumCalender.ocr" "StockLinoleumSizing0.i1";
connectAttr "StockLinoleumFines.opr" "StockLinoleumSizing1.i1";
connectAttr "StockLinoleumFormation.ocr" "StockLinoleumSizing2.i1";
connectAttr "StockLinoleumStriation.ocr" "StockLinoleumSizing3.i1";
connectAttr "StockLinoleumImpression.o1" "StockLinoleumPigment.v";
connectAttr "StockLinoleumSizing.o1" "StockLinoleumScatter.v";
connectAttr "StockLinoleumContact.o1" "StockLinoleumSection.v";
connectAttr "StockLinoleumSection.ocr" "StockLinoleumStrike.bv";
connectAttr "StockLinoleumPigment.oc" "StockLinoleum.base_color";
connectAttr "StockLinoleumScatter.ocr" "StockLinoleum.specular_roughness";
connectAttr "StockLinoleumStrike.o" "StockLinoleum.n";
connectAttr "StockLinoleum.out" "StockLinoleumSG.ss";
connectAttr "StockLinoleumBenchShape.iog" "StockLinoleumSG.dsm" -na;
connectAttr "StockLinoleumSG.msg" "materialInfo7.sg";
connectAttr "StockLinoleum.widthCm" "polyPlane7.w";
connectAttr "StockLinoleum.heightCm" "polyPlane7.h";
connectAttr "polyPlane7.out" "polyMoveVertex21.ip";
connectAttr "StockLinoleumBenchShape.wm" "polyMoveVertex21.mp";
connectAttr "polyMoveVertex21.out" "polyMoveVertex22.ip";
connectAttr "StockLinoleumBenchShape.wm" "polyMoveVertex22.mp";
connectAttr "StockLinoleumSection.ocr" "StockLinoleumReading.i1x";
connectAttr "StockLinoleumScatter.ocr" "StockLinoleumReading.i1y";
connectAttr "StockPulpReliefCeilingPaperFormationChart.o" "StockPulpReliefCeilingPaperFormation.uv"
		;
connectAttr "StockPulpReliefCeilingPaperFormationChart.ofs" "StockPulpReliefCeilingPaperFormation.fs"
		;
connectAttr "StockPulpReliefCeilingPaperStriationChart.o" "StockPulpReliefCeilingPaperStriation.uv"
		;
connectAttr "StockPulpReliefCeilingPaperStriationChart.ofs" "StockPulpReliefCeilingPaperStriation.fs"
		;
connectAttr "StockPulpReliefCeilingPaperFibreTipsChart.o" "StockPulpReliefCeilingPaperFibreTips.uv"
		;
connectAttr "StockPulpReliefCeilingPaperFibreTipsChart.ofs" "StockPulpReliefCeilingPaperFibreTips.fs"
		;
connectAttr "StockPulpReliefCeilingPaperFeltSideChart.o" "StockPulpReliefCeilingPaperFeltSide.uv"
		;
connectAttr "StockPulpReliefCeilingPaperFeltSideChart.ofs" "StockPulpReliefCeilingPaperFeltSide.fs"
		;
connectAttr "StockPulpReliefCeilingPaperFeltSide.ocr" "StockPulpReliefCeilingPaperFibreEnds.v"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre0.o" "StockPulpReliefCeilingPaperShortFibre.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre1.o" "StockPulpReliefCeilingPaperShortFibre.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre2.o" "StockPulpReliefCeilingPaperShortFibre.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperFibreTips.ocr" "StockPulpReliefCeilingPaperShortFibre0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFibreEnds.ocr" "StockPulpReliefCeilingPaperShortFibre1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperShortFibre2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperOutlineSpacing.o" "StockPulpReliefCeilingPaperOutline.uv"
		;
connectAttr "StockPulpReliefCeilingPaperOutlineSpacing.ofs" "StockPulpReliefCeilingPaperOutline.fs"
		;
connectAttr "StockPulpReliefCeilingPaperButtonSpacing.o" "StockPulpReliefCeilingPaperButton.uv"
		;
connectAttr "StockPulpReliefCeilingPaperButtonSpacing.ofs" "StockPulpReliefCeilingPaperButton.fs"
		;
connectAttr "StockPulpReliefCeilingPaperPetalSpacing.o" "StockPulpReliefCeilingPaperPetal.uv"
		;
connectAttr "StockPulpReliefCeilingPaperPetalSpacing.ofs" "StockPulpReliefCeilingPaperPetal.fs"
		;
connectAttr "StockPulpReliefCeilingPaperBudSpacing.o" "StockPulpReliefCeilingPaperBud.uv"
		;
connectAttr "StockPulpReliefCeilingPaperBudSpacing.ofs" "StockPulpReliefCeilingPaperBud.fs"
		;
connectAttr "StockPulpReliefCeilingPaperLeaves0.o" "StockPulpReliefCeilingPaperLeaves.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperLeaves1.o" "StockPulpReliefCeilingPaperLeaves.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperPetal.ocr" "StockPulpReliefCeilingPaperLeaves0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperBud.ocr" "StockPulpReliefCeilingPaperLeaves1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperReedSpacing.o" "StockPulpReliefCeilingPaperReed.uv"
		;
connectAttr "StockPulpReliefCeilingPaperReedSpacing.ofs" "StockPulpReliefCeilingPaperReed.fs"
		;
connectAttr "StockPulpReliefCeilingPaperMouldSpacing.o" "StockPulpReliefCeilingPaperMould.uv"
		;
connectAttr "StockPulpReliefCeilingPaperMouldSpacing.ofs" "StockPulpReliefCeilingPaperMould.fs"
		;
connectAttr "StockPulpReliefCeilingPaperCarving0.o" "StockPulpReliefCeilingPaperCarving.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperCarving1.o" "StockPulpReliefCeilingPaperCarving.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperCarving2.o" "StockPulpReliefCeilingPaperCarving.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperMould.ocr" "StockPulpReliefCeilingPaperCarving0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperReed.ocr" "StockPulpReliefCeilingPaperCarving1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperButton.ocr" "StockPulpReliefCeilingPaperCarving2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperOutline.ocr" "StockPulpReliefCeilingPaperPressing.c1r"
		;
connectAttr "StockPulpReliefCeilingPaperCarving.o1" "StockPulpReliefCeilingPaperPressing.c2r"
		;
connectAttr "StockPulpReliefCeilingPaperLeaves.o1" "StockPulpReliefCeilingPaperPressing.b"
		;
connectAttr "StockPulpReliefCeilingPaperImpression0.o" "StockPulpReliefCeilingPaperImpression.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperImpression1.o" "StockPulpReliefCeilingPaperImpression.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperImpression2.o" "StockPulpReliefCeilingPaperImpression.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperImpression3.o" "StockPulpReliefCeilingPaperImpression.i1[3]"
		;
connectAttr "StockPulpReliefCeilingPaperCarving.o1" "StockPulpReliefCeilingPaperImpression0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFormation.ocr" "StockPulpReliefCeilingPaperImpression1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperImpression2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre.o1" "StockPulpReliefCeilingPaperImpression3.i1"
		;
connectAttr "StockPulpReliefCeilingPaperContact0.o" "StockPulpReliefCeilingPaperContact.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperContact1.o" "StockPulpReliefCeilingPaperContact.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperContact2.o" "StockPulpReliefCeilingPaperContact.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperContact3.o" "StockPulpReliefCeilingPaperContact.i1[3]"
		;
connectAttr "StockPulpReliefCeilingPaperPressing.opr" "StockPulpReliefCeilingPaperContact0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperContact1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre.o1" "StockPulpReliefCeilingPaperContact2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFormation.ocr" "StockPulpReliefCeilingPaperContact3.i1"
		;
connectAttr "StockPulpReliefCeilingPaperSizing0.o" "StockPulpReliefCeilingPaperSizing.i1[0]"
		;
connectAttr "StockPulpReliefCeilingPaperSizing1.o" "StockPulpReliefCeilingPaperSizing.i1[1]"
		;
connectAttr "StockPulpReliefCeilingPaperSizing2.o" "StockPulpReliefCeilingPaperSizing.i1[2]"
		;
connectAttr "StockPulpReliefCeilingPaperSizing3.o" "StockPulpReliefCeilingPaperSizing.i1[3]"
		;
connectAttr "StockPulpReliefCeilingPaperMould.ocr" "StockPulpReliefCeilingPaperSizing0.i1"
		;
connectAttr "StockPulpReliefCeilingPaperShortFibre.o1" "StockPulpReliefCeilingPaperSizing1.i1"
		;
connectAttr "StockPulpReliefCeilingPaperFormation.ocr" "StockPulpReliefCeilingPaperSizing2.i1"
		;
connectAttr "StockPulpReliefCeilingPaperStriation.ocr" "StockPulpReliefCeilingPaperSizing3.i1"
		;
connectAttr "StockPulpReliefCeilingPaperImpression.o1" "StockPulpReliefCeilingPaperPigment.v"
		;
connectAttr "StockPulpReliefCeilingPaperSizing.o1" "StockPulpReliefCeilingPaperScatter.v"
		;
connectAttr "StockPulpReliefCeilingPaperContact.o1" "StockPulpReliefCeilingPaperSection.v"
		;
connectAttr "StockPulpReliefCeilingPaperSection.ocr" "StockPulpReliefCeilingPaperStrike.bv"
		;
connectAttr "StockPulpReliefCeilingPaperPigment.oc" "StockPulpReliefCeilingPaper.base_color"
		;
connectAttr "StockPulpReliefCeilingPaperScatter.ocr" "StockPulpReliefCeilingPaper.specular_roughness"
		;
connectAttr "StockPulpReliefCeilingPaperStrike.o" "StockPulpReliefCeilingPaper.n"
		;
connectAttr "StockPulpReliefCeilingPaper.out" "StockPulpReliefCeilingPaperSG.ss"
		;
connectAttr "StockPulpReliefCeilingPaperBenchShape.iog" "StockPulpReliefCeilingPaperSG.dsm"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSG.msg" "materialInfo8.sg";
connectAttr "StockPulpReliefCeilingPaper.widthCm" "polyPlane8.w";
connectAttr "StockPulpReliefCeilingPaper.heightCm" "polyPlane8.h";
connectAttr "polyPlane8.out" "polyMoveVertex23.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex23.mp";
connectAttr "polyMoveVertex23.out" "polyMoveVertex24.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex24.mp";
connectAttr "polyMoveVertex24.out" "polyMoveVertex25.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex25.mp";
connectAttr "polyMoveVertex25.out" "polyMoveVertex26.ip";
connectAttr "StockPulpReliefCeilingPaperBenchShape.wm" "polyMoveVertex26.mp";
connectAttr "StockPulpReliefCeilingPaperSection.ocr" "StockPulpReliefCeilingPaperReading.i1x"
		;
connectAttr "StockPulpReliefCeilingPaperScatter.ocr" "StockPulpReliefCeilingPaperReading.i1y"
		;
connectAttr "StockImitationGiltLeatherHangingFormationChart.o" "StockImitationGiltLeatherHangingFormation.uv"
		;
connectAttr "StockImitationGiltLeatherHangingFormationChart.ofs" "StockImitationGiltLeatherHangingFormation.fs"
		;
connectAttr "StockImitationGiltLeatherHangingStriationChart.o" "StockImitationGiltLeatherHangingStriation.uv"
		;
connectAttr "StockImitationGiltLeatherHangingStriationChart.ofs" "StockImitationGiltLeatherHangingStriation.fs"
		;
connectAttr "StockImitationGiltLeatherHangingFibreTipsChart.o" "StockImitationGiltLeatherHangingFibreTips.uv"
		;
connectAttr "StockImitationGiltLeatherHangingFibreTipsChart.ofs" "StockImitationGiltLeatherHangingFibreTips.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrushedDustChart.o" "StockImitationGiltLeatherHangingCrushedDust.uv"
		;
connectAttr "StockImitationGiltLeatherHangingCrushedDustChart.ofs" "StockImitationGiltLeatherHangingCrushedDust.fs"
		;
connectAttr "StockImitationGiltLeatherHangingCrushedDust.ocr" "StockImitationGiltLeatherHangingMineralEdges.v"
		;
connectAttr "StockImitationGiltLeatherHangingMineralEdges.ocr" "StockImitationGiltLeatherHangingFines.c1r"
		;
connectAttr "StockImitationGiltLeatherHangingFibreTips.ocr" "StockImitationGiltLeatherHangingFines.c2r"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingFines.b"
		;
connectAttr "StockImitationGiltLeatherHangingOutlineSpacing.o" "StockImitationGiltLeatherHangingOutline.uv"
		;
connectAttr "StockImitationGiltLeatherHangingOutlineSpacing.ofs" "StockImitationGiltLeatherHangingOutline.fs"
		;
connectAttr "StockImitationGiltLeatherHangingButtonSpacing.o" "StockImitationGiltLeatherHangingButton.uv"
		;
connectAttr "StockImitationGiltLeatherHangingButtonSpacing.ofs" "StockImitationGiltLeatherHangingButton.fs"
		;
connectAttr "StockImitationGiltLeatherHangingPetalSpacing.o" "StockImitationGiltLeatherHangingPetal.uv"
		;
connectAttr "StockImitationGiltLeatherHangingPetalSpacing.ofs" "StockImitationGiltLeatherHangingPetal.fs"
		;
connectAttr "StockImitationGiltLeatherHangingBudSpacing.o" "StockImitationGiltLeatherHangingBud.uv"
		;
connectAttr "StockImitationGiltLeatherHangingBudSpacing.ofs" "StockImitationGiltLeatherHangingBud.fs"
		;
connectAttr "StockImitationGiltLeatherHangingLeaves0.o" "StockImitationGiltLeatherHangingLeaves.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingLeaves1.o" "StockImitationGiltLeatherHangingLeaves.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingPetal.ocr" "StockImitationGiltLeatherHangingLeaves0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingBud.ocr" "StockImitationGiltLeatherHangingLeaves1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingReedSpacing.o" "StockImitationGiltLeatherHangingReed.uv"
		;
connectAttr "StockImitationGiltLeatherHangingReedSpacing.ofs" "StockImitationGiltLeatherHangingReed.fs"
		;
connectAttr "StockImitationGiltLeatherHangingChainSpacing.o" "StockImitationGiltLeatherHangingChain.uv"
		;
connectAttr "StockImitationGiltLeatherHangingChainSpacing.ofs" "StockImitationGiltLeatherHangingChain.fs"
		;
connectAttr "StockImitationGiltLeatherHangingGiltBand0.o" "StockImitationGiltLeatherHangingGiltBand.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingGiltBand1.o" "StockImitationGiltLeatherHangingGiltBand.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingGiltBand2.o" "StockImitationGiltLeatherHangingGiltBand.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingGiltBand3.o" "StockImitationGiltLeatherHangingGiltBand.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingOutline.ocr" "StockImitationGiltLeatherHangingGiltBand0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingChain.ocr" "StockImitationGiltLeatherHangingGiltBand1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingLeaves.o1" "StockImitationGiltLeatherHangingGiltBand2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingButton.ocr" "StockImitationGiltLeatherHangingGiltBand3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingGiltBand.o1" "StockImitationGiltLeatherHangingStamp.v"
		;
connectAttr "StockImitationGiltLeatherHangingStamp.ocr" "StockImitationGiltLeatherHangingBronze.c1r"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingBronze.c2r"
		;
connectAttr "StockImitationGiltLeatherHangingReed.ocr" "StockImitationGiltLeatherHangingBronze.b"
		;
connectAttr "StockImitationGiltLeatherHangingImpression0.o" "StockImitationGiltLeatherHangingImpression.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingImpression1.o" "StockImitationGiltLeatherHangingImpression.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingImpression2.o" "StockImitationGiltLeatherHangingImpression.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingImpression3.o" "StockImitationGiltLeatherHangingImpression.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingStamp.ocr" "StockImitationGiltLeatherHangingImpression0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFormation.ocr" "StockImitationGiltLeatherHangingImpression1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingImpression2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingImpression3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingContact0.o" "StockImitationGiltLeatherHangingContact.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingContact1.o" "StockImitationGiltLeatherHangingContact.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingContact2.o" "StockImitationGiltLeatherHangingContact.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingContact3.o" "StockImitationGiltLeatherHangingContact.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingGiltBand.o1" "StockImitationGiltLeatherHangingContact0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingContact1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingContact2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFormation.ocr" "StockImitationGiltLeatherHangingContact3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingSizing0.o" "StockImitationGiltLeatherHangingSizing.i1[0]"
		;
connectAttr "StockImitationGiltLeatherHangingSizing1.o" "StockImitationGiltLeatherHangingSizing.i1[1]"
		;
connectAttr "StockImitationGiltLeatherHangingSizing2.o" "StockImitationGiltLeatherHangingSizing.i1[2]"
		;
connectAttr "StockImitationGiltLeatherHangingSizing3.o" "StockImitationGiltLeatherHangingSizing.i1[3]"
		;
connectAttr "StockImitationGiltLeatherHangingBronze.opr" "StockImitationGiltLeatherHangingSizing0.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFines.opr" "StockImitationGiltLeatherHangingSizing1.i1"
		;
connectAttr "StockImitationGiltLeatherHangingFormation.ocr" "StockImitationGiltLeatherHangingSizing2.i1"
		;
connectAttr "StockImitationGiltLeatherHangingStriation.ocr" "StockImitationGiltLeatherHangingSizing3.i1"
		;
connectAttr "StockImitationGiltLeatherHangingImpression.o1" "StockImitationGiltLeatherHangingPigment.v"
		;
connectAttr "StockImitationGiltLeatherHangingSizing.o1" "StockImitationGiltLeatherHangingScatter.v"
		;
connectAttr "StockImitationGiltLeatherHangingContact.o1" "StockImitationGiltLeatherHangingSection.v"
		;
connectAttr "StockImitationGiltLeatherHangingSection.ocr" "StockImitationGiltLeatherHangingStrike.bv"
		;
connectAttr "StockImitationGiltLeatherHangingPigment.oc" "StockImitationGiltLeatherHanging.base_color"
		;
connectAttr "StockImitationGiltLeatherHangingScatter.ocr" "StockImitationGiltLeatherHanging.specular_roughness"
		;
connectAttr "StockImitationGiltLeatherHangingStrike.o" "StockImitationGiltLeatherHanging.n"
		;
connectAttr "StockImitationGiltLeatherHanging.out" "StockImitationGiltLeatherHangingSG.ss"
		;
connectAttr "StockImitationGiltLeatherHangingBenchShape.iog" "StockImitationGiltLeatherHangingSG.dsm"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSG.msg" "materialInfo9.sg";
connectAttr "StockImitationGiltLeatherHanging.widthCm" "polyPlane9.w";
connectAttr "StockImitationGiltLeatherHanging.heightCm" "polyPlane9.h";
connectAttr "polyPlane9.out" "polyMoveVertex27.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex27.mp"
		;
connectAttr "polyMoveVertex27.out" "polyMoveVertex28.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex28.mp"
		;
connectAttr "polyMoveVertex28.out" "polyMoveVertex29.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex29.mp"
		;
connectAttr "polyMoveVertex29.out" "polyMoveVertex30.ip";
connectAttr "StockImitationGiltLeatherHangingBenchShape.wm" "polyMoveVertex30.mp"
		;
connectAttr "StockImitationGiltLeatherHangingSection.ocr" "StockImitationGiltLeatherHangingReading.i1x"
		;
connectAttr "StockImitationGiltLeatherHangingScatter.ocr" "StockImitationGiltLeatherHangingReading.i1y"
		;
connectAttr "StockWoodgrainPaperHangingFormationChart.o" "StockWoodgrainPaperHangingFormation.uv"
		;
connectAttr "StockWoodgrainPaperHangingFormationChart.ofs" "StockWoodgrainPaperHangingFormation.fs"
		;
connectAttr "StockWoodgrainPaperHangingStriationChart.o" "StockWoodgrainPaperHangingStriation.uv"
		;
connectAttr "StockWoodgrainPaperHangingStriationChart.ofs" "StockWoodgrainPaperHangingStriation.fs"
		;
connectAttr "StockWoodgrainPaperHangingFibreTipsChart.o" "StockWoodgrainPaperHangingFibreTips.uv"
		;
connectAttr "StockWoodgrainPaperHangingFibreTipsChart.ofs" "StockWoodgrainPaperHangingFibreTips.fs"
		;
connectAttr "StockWoodgrainPaperHangingFeltSideChart.o" "StockWoodgrainPaperHangingFeltSide.uv"
		;
connectAttr "StockWoodgrainPaperHangingFeltSideChart.ofs" "StockWoodgrainPaperHangingFeltSide.fs"
		;
connectAttr "StockWoodgrainPaperHangingFeltSide.ocr" "StockWoodgrainPaperHangingFibreEnds.v"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre0.o" "StockWoodgrainPaperHangingShortFibre.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre1.o" "StockWoodgrainPaperHangingShortFibre.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre2.o" "StockWoodgrainPaperHangingShortFibre.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingFibreTips.ocr" "StockWoodgrainPaperHangingShortFibre0.i1"
		;
connectAttr "StockWoodgrainPaperHangingFibreEnds.ocr" "StockWoodgrainPaperHangingShortFibre1.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingShortFibre2.i1"
		;
connectAttr "StockWoodgrainPaperHangingGroundSpacing.o" "StockWoodgrainPaperHangingGround.uv"
		;
connectAttr "StockWoodgrainPaperHangingGroundSpacing.ofs" "StockWoodgrainPaperHangingGround.fs"
		;
connectAttr "StockWoodgrainPaperHangingRaysChart.o" "StockWoodgrainPaperHangingRays.uv"
		;
connectAttr "StockWoodgrainPaperHangingRaysChart.ofs" "StockWoodgrainPaperHangingRays.fs"
		;
connectAttr "StockWoodgrainPaperHangingRays.ocr" "StockWoodgrainPaperHangingPrintedRay.v"
		;
connectAttr "StockWoodgrainPaperHangingGround.ocr" "StockWoodgrainPaperHangingComb.c1r"
		;
connectAttr "StockWoodgrainPaperHangingPrintedRay.ocr" "StockWoodgrainPaperHangingComb.c2r"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingComb.b"
		;
connectAttr "StockWoodgrainPaperHangingRoller0.o" "StockWoodgrainPaperHangingRoller.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingRoller1.o" "StockWoodgrainPaperHangingRoller.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingRoller0.i1"
		;
connectAttr "StockWoodgrainPaperHangingPrintedRay.ocr" "StockWoodgrainPaperHangingRoller1.i1"
		;
connectAttr "StockWoodgrainPaperHangingImpression0.o" "StockWoodgrainPaperHangingImpression.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingImpression1.o" "StockWoodgrainPaperHangingImpression.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingImpression2.o" "StockWoodgrainPaperHangingImpression.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingImpression3.o" "StockWoodgrainPaperHangingImpression.i1[3]"
		;
connectAttr "StockWoodgrainPaperHangingComb.opr" "StockWoodgrainPaperHangingImpression0.i1"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingImpression1.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingImpression2.i1"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingImpression3.i1"
		;
connectAttr "StockWoodgrainPaperHangingContact0.o" "StockWoodgrainPaperHangingContact.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingContact1.o" "StockWoodgrainPaperHangingContact.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingContact2.o" "StockWoodgrainPaperHangingContact.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingContact3.o" "StockWoodgrainPaperHangingContact.i1[3]"
		;
connectAttr "StockWoodgrainPaperHangingRoller.o1" "StockWoodgrainPaperHangingContact0.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingContact1.i1"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingContact2.i1"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingContact3.i1"
		;
connectAttr "StockWoodgrainPaperHangingSizing0.o" "StockWoodgrainPaperHangingSizing.i1[0]"
		;
connectAttr "StockWoodgrainPaperHangingSizing1.o" "StockWoodgrainPaperHangingSizing.i1[1]"
		;
connectAttr "StockWoodgrainPaperHangingSizing2.o" "StockWoodgrainPaperHangingSizing.i1[2]"
		;
connectAttr "StockWoodgrainPaperHangingSizing3.o" "StockWoodgrainPaperHangingSizing.i1[3]"
		;
connectAttr "StockWoodgrainPaperHangingGround.ocr" "StockWoodgrainPaperHangingSizing0.i1"
		;
connectAttr "StockWoodgrainPaperHangingShortFibre.o1" "StockWoodgrainPaperHangingSizing1.i1"
		;
connectAttr "StockWoodgrainPaperHangingFormation.ocr" "StockWoodgrainPaperHangingSizing2.i1"
		;
connectAttr "StockWoodgrainPaperHangingStriation.ocr" "StockWoodgrainPaperHangingSizing3.i1"
		;
connectAttr "StockWoodgrainPaperHangingImpression.o1" "StockWoodgrainPaperHangingPigment.v"
		;
connectAttr "StockWoodgrainPaperHangingSizing.o1" "StockWoodgrainPaperHangingScatter.v"
		;
connectAttr "StockWoodgrainPaperHangingContact.o1" "StockWoodgrainPaperHangingSection.v"
		;
connectAttr "StockWoodgrainPaperHangingSection.ocr" "StockWoodgrainPaperHangingStrike.bv"
		;
connectAttr "StockWoodgrainPaperHangingPigment.oc" "StockWoodgrainPaperHanging.base_color"
		;
connectAttr "StockWoodgrainPaperHangingScatter.ocr" "StockWoodgrainPaperHanging.specular_roughness"
		;
connectAttr "StockWoodgrainPaperHangingStrike.o" "StockWoodgrainPaperHanging.n";
connectAttr "StockWoodgrainPaperHanging.out" "StockWoodgrainPaperHangingSG.ss";
connectAttr "StockWoodgrainPaperHangingBenchShape.iog" "StockWoodgrainPaperHangingSG.dsm"
		 -na;
connectAttr "StockWoodgrainPaperHangingSG.msg" "materialInfo10.sg";
connectAttr "StockWoodgrainPaperHanging.widthCm" "polyPlane10.w";
connectAttr "StockWoodgrainPaperHanging.heightCm" "polyPlane10.h";
connectAttr "polyPlane10.out" "polyMoveVertex31.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex31.mp";
connectAttr "polyMoveVertex31.out" "polyMoveVertex32.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex32.mp";
connectAttr "polyMoveVertex32.out" "polyMoveVertex33.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex33.mp";
connectAttr "polyMoveVertex33.out" "polyMoveVertex34.ip";
connectAttr "StockWoodgrainPaperHangingBenchShape.wm" "polyMoveVertex34.mp";
connectAttr "StockWoodgrainPaperHangingSection.ocr" "StockWoodgrainPaperHangingReading.i1x"
		;
connectAttr "StockWoodgrainPaperHangingScatter.ocr" "StockWoodgrainPaperHangingReading.i1y"
		;
connectAttr "StockInlaidCorkFloorCoveringFormationChart.o" "StockInlaidCorkFloorCoveringFormation.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringFormationChart.ofs" "StockInlaidCorkFloorCoveringFormation.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringStriationChart.o" "StockInlaidCorkFloorCoveringStriation.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringStriationChart.ofs" "StockInlaidCorkFloorCoveringStriation.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringFibreTipsChart.o" "StockInlaidCorkFloorCoveringFibreTips.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringFibreTipsChart.ofs" "StockInlaidCorkFloorCoveringFibreTips.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringCrushedDustChart.o" "StockInlaidCorkFloorCoveringCrushedDust.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringCrushedDustChart.ofs" "StockInlaidCorkFloorCoveringCrushedDust.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringCrushedDust.ocr" "StockInlaidCorkFloorCoveringMineralEdges.v"
		;
connectAttr "StockInlaidCorkFloorCoveringMineralEdges.ocr" "StockInlaidCorkFloorCoveringFines.c1r"
		;
connectAttr "StockInlaidCorkFloorCoveringFibreTips.ocr" "StockInlaidCorkFloorCoveringFines.c2r"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringFines.b"
		;
connectAttr "StockInlaidCorkFloorCoveringMosaicSpacing.o" "StockInlaidCorkFloorCoveringMosaic.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringMosaicSpacing.ofs" "StockInlaidCorkFloorCoveringMosaic.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringToolSpacing.o" "StockInlaidCorkFloorCoveringTool.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringToolSpacing.ofs" "StockInlaidCorkFloorCoveringTool.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringInsertSpacing.o" "StockInlaidCorkFloorCoveringInsert.uv"
		;
connectAttr "StockInlaidCorkFloorCoveringInsertSpacing.ofs" "StockInlaidCorkFloorCoveringInsert.fs"
		;
connectAttr "StockInlaidCorkFloorCoveringBlock0.o" "StockInlaidCorkFloorCoveringBlock.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringBlock1.o" "StockInlaidCorkFloorCoveringBlock.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringBlock2.o" "StockInlaidCorkFloorCoveringBlock.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringTool.ocr" "StockInlaidCorkFloorCoveringBlock0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringMosaic.ocr" "StockInlaidCorkFloorCoveringBlock1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringInsert.ocr" "StockInlaidCorkFloorCoveringBlock2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringBlock.o1" "StockInlaidCorkFloorCoveringBorder.v"
		;
connectAttr "StockInlaidCorkFloorCoveringBorder.ocr" "StockInlaidCorkFloorCoveringCorkMix.c1r"
		;
connectAttr "StockInlaidCorkFloorCoveringTool.ocr" "StockInlaidCorkFloorCoveringCorkMix.c2r"
		;
connectAttr "StockInlaidCorkFloorCoveringMosaic.ocr" "StockInlaidCorkFloorCoveringCorkMix.b"
		;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules0.o" "StockInlaidCorkFloorCoveringPressedGranules.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules1.o" "StockInlaidCorkFloorCoveringPressedGranules.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules2.o" "StockInlaidCorkFloorCoveringPressedGranules.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringPressedGranules0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringInsert.ocr" "StockInlaidCorkFloorCoveringPressedGranules1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringMosaic.ocr" "StockInlaidCorkFloorCoveringPressedGranules2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression0.o" "StockInlaidCorkFloorCoveringImpression.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression1.o" "StockInlaidCorkFloorCoveringImpression.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression2.o" "StockInlaidCorkFloorCoveringImpression.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression3.o" "StockInlaidCorkFloorCoveringImpression.i1[3]"
		;
connectAttr "StockInlaidCorkFloorCoveringCorkMix.opr" "StockInlaidCorkFloorCoveringImpression0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.ocr" "StockInlaidCorkFloorCoveringImpression1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringImpression2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFines.opr" "StockInlaidCorkFloorCoveringImpression3.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringContact0.o" "StockInlaidCorkFloorCoveringContact.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringContact1.o" "StockInlaidCorkFloorCoveringContact.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringContact2.o" "StockInlaidCorkFloorCoveringContact.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringContact3.o" "StockInlaidCorkFloorCoveringContact.i1[3]"
		;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules.o1" "StockInlaidCorkFloorCoveringContact0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringContact1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFines.opr" "StockInlaidCorkFloorCoveringContact2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.ocr" "StockInlaidCorkFloorCoveringContact3.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing0.o" "StockInlaidCorkFloorCoveringSizing.i1[0]"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing1.o" "StockInlaidCorkFloorCoveringSizing.i1[1]"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing2.o" "StockInlaidCorkFloorCoveringSizing.i1[2]"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing3.o" "StockInlaidCorkFloorCoveringSizing.i1[3]"
		;
connectAttr "StockInlaidCorkFloorCoveringInsert.ocr" "StockInlaidCorkFloorCoveringSizing0.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFines.opr" "StockInlaidCorkFloorCoveringSizing1.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.ocr" "StockInlaidCorkFloorCoveringSizing2.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringStriation.ocr" "StockInlaidCorkFloorCoveringSizing3.i1"
		;
connectAttr "StockInlaidCorkFloorCoveringImpression.o1" "StockInlaidCorkFloorCoveringPigment.v"
		;
connectAttr "StockInlaidCorkFloorCoveringSizing.o1" "StockInlaidCorkFloorCoveringScatter.v"
		;
connectAttr "StockInlaidCorkFloorCoveringContact.o1" "StockInlaidCorkFloorCoveringSection.v"
		;
connectAttr "StockInlaidCorkFloorCoveringSection.ocr" "StockInlaidCorkFloorCoveringStrike.bv"
		;
connectAttr "StockInlaidCorkFloorCoveringPigment.oc" "StockInlaidCorkFloorCovering.base_color"
		;
connectAttr "StockInlaidCorkFloorCoveringScatter.ocr" "StockInlaidCorkFloorCovering.specular_roughness"
		;
connectAttr "StockInlaidCorkFloorCoveringStrike.o" "StockInlaidCorkFloorCovering.n"
		;
connectAttr "StockInlaidCorkFloorCovering.out" "StockInlaidCorkFloorCoveringSG.ss"
		;
connectAttr "StockInlaidCorkFloorCoveringBenchShape.iog" "StockInlaidCorkFloorCoveringSG.dsm"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSG.msg" "materialInfo11.sg";
connectAttr "StockInlaidCorkFloorCovering.widthCm" "polyPlane11.w";
connectAttr "StockInlaidCorkFloorCovering.heightCm" "polyPlane11.h";
connectAttr "polyPlane11.out" "polyMoveVertex35.ip";
connectAttr "StockInlaidCorkFloorCoveringBenchShape.wm" "polyMoveVertex35.mp";
connectAttr "polyMoveVertex35.out" "polyMoveVertex36.ip";
connectAttr "StockInlaidCorkFloorCoveringBenchShape.wm" "polyMoveVertex36.mp";
connectAttr "StockInlaidCorkFloorCoveringSection.ocr" "StockInlaidCorkFloorCoveringReading.i1x"
		;
connectAttr "StockInlaidCorkFloorCoveringScatter.ocr" "StockInlaidCorkFloorCoveringReading.i1y"
		;
connectAttr "StockEmbossedBookbindersClothFormationChart.o" "StockEmbossedBookbindersClothFormation.uv"
		;
connectAttr "StockEmbossedBookbindersClothFormationChart.ofs" "StockEmbossedBookbindersClothFormation.fs"
		;
connectAttr "StockEmbossedBookbindersClothStriationChart.o" "StockEmbossedBookbindersClothStriation.uv"
		;
connectAttr "StockEmbossedBookbindersClothStriationChart.ofs" "StockEmbossedBookbindersClothStriation.fs"
		;
connectAttr "StockEmbossedBookbindersClothFibreTipsChart.o" "StockEmbossedBookbindersClothFibreTips.uv"
		;
connectAttr "StockEmbossedBookbindersClothFibreTipsChart.ofs" "StockEmbossedBookbindersClothFibreTips.fs"
		;
connectAttr "StockEmbossedBookbindersClothLoomEndSpacing.o" "StockEmbossedBookbindersClothLoomEnd.uv"
		;
connectAttr "StockEmbossedBookbindersClothLoomEndSpacing.ofs" "StockEmbossedBookbindersClothLoomEnd.fs"
		;
connectAttr "StockEmbossedBookbindersClothLoomPickSpacing.o" "StockEmbossedBookbindersClothLoomPick.uv"
		;
connectAttr "StockEmbossedBookbindersClothLoomPickSpacing.ofs" "StockEmbossedBookbindersClothLoomPick.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift0Spacing.o" "StockEmbossedBookbindersClothTwillLift0.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift0Spacing.ofs" "StockEmbossedBookbindersClothTwillLift0.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift1Spacing.o" "StockEmbossedBookbindersClothTwillLift1.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift1Spacing.ofs" "StockEmbossedBookbindersClothTwillLift1.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift2Spacing.o" "StockEmbossedBookbindersClothTwillLift2.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift2Spacing.ofs" "StockEmbossedBookbindersClothTwillLift2.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift3Spacing.o" "StockEmbossedBookbindersClothTwillLift3.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift3Spacing.ofs" "StockEmbossedBookbindersClothTwillLift3.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillShuttleSpacing.o" "StockEmbossedBookbindersClothTwillShuttle.uv"
		;
connectAttr "StockEmbossedBookbindersClothTwillShuttleSpacing.ofs" "StockEmbossedBookbindersClothTwillShuttle.fs"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift0.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[0].ec"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift1.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[1].ec"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift2.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[2].ec"
		;
connectAttr "StockEmbossedBookbindersClothTwillLift3.oc" "StockEmbossedBookbindersClothTwillShuttle.cel[3].ec"
		;
connectAttr "StockEmbossedBookbindersClothLoomEnd.ocr" "StockEmbossedBookbindersClothFloat.c1r"
		;
connectAttr "StockEmbossedBookbindersClothLoomPick.ocr" "StockEmbossedBookbindersClothFloat.c2r"
		;
connectAttr "StockEmbossedBookbindersClothTwillShuttle.ocr" "StockEmbossedBookbindersClothFloat.b"
		;
connectAttr "StockEmbossedBookbindersClothThread0.o" "StockEmbossedBookbindersClothThread.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothThread1.o" "StockEmbossedBookbindersClothThread.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothFloat.opr" "StockEmbossedBookbindersClothThread0.i1"
		;
connectAttr "StockEmbossedBookbindersClothFibreTips.ocr" "StockEmbossedBookbindersClothThread1.i1"
		;
connectAttr "StockEmbossedBookbindersClothWarpSpacing.o" "StockEmbossedBookbindersClothWarp.uv"
		;
connectAttr "StockEmbossedBookbindersClothWarpSpacing.ofs" "StockEmbossedBookbindersClothWarp.fs"
		;
connectAttr "StockEmbossedBookbindersClothFillSpacing.o" "StockEmbossedBookbindersClothFill.uv"
		;
connectAttr "StockEmbossedBookbindersClothFillSpacing.ofs" "StockEmbossedBookbindersClothFill.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0Spacing.o" "StockEmbossedBookbindersClothPatternLift0.uv"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0Spacing.ofs" "StockEmbossedBookbindersClothPatternLift0.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift1Spacing.o" "StockEmbossedBookbindersClothPatternLift1.uv"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift1Spacing.ofs" "StockEmbossedBookbindersClothPatternLift1.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternShuttleSpacing.o" "StockEmbossedBookbindersClothPatternShuttle.uv"
		;
connectAttr "StockEmbossedBookbindersClothPatternShuttleSpacing.ofs" "StockEmbossedBookbindersClothPatternShuttle.fs"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0.oc" "StockEmbossedBookbindersClothPatternShuttle.cel[0].ec"
		;
connectAttr "StockEmbossedBookbindersClothPatternLift1.oc" "StockEmbossedBookbindersClothPatternShuttle.cel[1].ec"
		;
connectAttr "StockEmbossedBookbindersClothWarp.ocr" "StockEmbossedBookbindersClothFloatRow.c1r"
		;
connectAttr "StockEmbossedBookbindersClothFill.ocr" "StockEmbossedBookbindersClothFloatRow.c2r"
		;
connectAttr "StockEmbossedBookbindersClothPatternShuttle.ocr" "StockEmbossedBookbindersClothFloatRow.b"
		;
connectAttr "StockEmbossedBookbindersClothEmbossSpacing.o" "StockEmbossedBookbindersClothEmboss.uv"
		;
connectAttr "StockEmbossedBookbindersClothEmbossSpacing.ofs" "StockEmbossedBookbindersClothEmboss.fs"
		;
connectAttr "StockEmbossedBookbindersClothCloth0.o" "StockEmbossedBookbindersClothCloth.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothCloth1.o" "StockEmbossedBookbindersClothCloth.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothFloatRow.opr" "StockEmbossedBookbindersClothCloth0.i1"
		;
connectAttr "StockEmbossedBookbindersClothEmboss.ocr" "StockEmbossedBookbindersClothCloth1.i1"
		;
connectAttr "StockEmbossedBookbindersClothFloatRow.opr" "StockEmbossedBookbindersClothStamp.c1r"
		;
connectAttr "StockEmbossedBookbindersClothEmboss.ocr" "StockEmbossedBookbindersClothStamp.c2r"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothStamp.b"
		;
connectAttr "StockEmbossedBookbindersClothImpression0.o" "StockEmbossedBookbindersClothImpression.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothImpression1.o" "StockEmbossedBookbindersClothImpression.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothImpression2.o" "StockEmbossedBookbindersClothImpression.i1[2]"
		;
connectAttr "StockEmbossedBookbindersClothImpression3.o" "StockEmbossedBookbindersClothImpression.i1[3]"
		;
connectAttr "StockEmbossedBookbindersClothStamp.opr" "StockEmbossedBookbindersClothImpression0.i1"
		;
connectAttr "StockEmbossedBookbindersClothFormation.ocr" "StockEmbossedBookbindersClothImpression1.i1"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothImpression2.i1"
		;
connectAttr "StockEmbossedBookbindersClothThread.o1" "StockEmbossedBookbindersClothImpression3.i1"
		;
connectAttr "StockEmbossedBookbindersClothContact0.o" "StockEmbossedBookbindersClothContact.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothContact1.o" "StockEmbossedBookbindersClothContact.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothContact2.o" "StockEmbossedBookbindersClothContact.i1[2]"
		;
connectAttr "StockEmbossedBookbindersClothContact3.o" "StockEmbossedBookbindersClothContact.i1[3]"
		;
connectAttr "StockEmbossedBookbindersClothCloth.o1" "StockEmbossedBookbindersClothContact0.i1"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothContact1.i1"
		;
connectAttr "StockEmbossedBookbindersClothThread.o1" "StockEmbossedBookbindersClothContact2.i1"
		;
connectAttr "StockEmbossedBookbindersClothFormation.ocr" "StockEmbossedBookbindersClothContact3.i1"
		;
connectAttr "StockEmbossedBookbindersClothSizing0.o" "StockEmbossedBookbindersClothSizing.i1[0]"
		;
connectAttr "StockEmbossedBookbindersClothSizing1.o" "StockEmbossedBookbindersClothSizing.i1[1]"
		;
connectAttr "StockEmbossedBookbindersClothSizing2.o" "StockEmbossedBookbindersClothSizing.i1[2]"
		;
connectAttr "StockEmbossedBookbindersClothSizing3.o" "StockEmbossedBookbindersClothSizing.i1[3]"
		;
connectAttr "StockEmbossedBookbindersClothEmboss.ocr" "StockEmbossedBookbindersClothSizing0.i1"
		;
connectAttr "StockEmbossedBookbindersClothThread.o1" "StockEmbossedBookbindersClothSizing1.i1"
		;
connectAttr "StockEmbossedBookbindersClothFormation.ocr" "StockEmbossedBookbindersClothSizing2.i1"
		;
connectAttr "StockEmbossedBookbindersClothStriation.ocr" "StockEmbossedBookbindersClothSizing3.i1"
		;
connectAttr "StockEmbossedBookbindersClothImpression.o1" "StockEmbossedBookbindersClothPigment.v"
		;
connectAttr "StockEmbossedBookbindersClothSizing.o1" "StockEmbossedBookbindersClothScatter.v"
		;
connectAttr "StockEmbossedBookbindersClothContact.o1" "StockEmbossedBookbindersClothSection.v"
		;
connectAttr "StockEmbossedBookbindersClothSection.ocr" "StockEmbossedBookbindersClothStrike.bv"
		;
connectAttr "StockEmbossedBookbindersClothPigment.oc" "StockEmbossedBookbindersCloth.base_color"
		;
connectAttr "StockEmbossedBookbindersClothScatter.ocr" "StockEmbossedBookbindersCloth.specular_roughness"
		;
connectAttr "StockEmbossedBookbindersClothStrike.o" "StockEmbossedBookbindersCloth.n"
		;
connectAttr "StockEmbossedBookbindersCloth.out" "StockEmbossedBookbindersClothSG.ss"
		;
connectAttr "StockEmbossedBookbindersClothBenchShape.iog" "StockEmbossedBookbindersClothSG.dsm"
		 -na;
connectAttr "StockEmbossedBookbindersClothSG.msg" "materialInfo12.sg";
connectAttr "StockEmbossedBookbindersCloth.widthCm" "polyPlane12.w";
connectAttr "StockEmbossedBookbindersCloth.heightCm" "polyPlane12.h";
connectAttr "polyPlane12.out" "polyMoveVertex37.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex37.mp";
connectAttr "polyMoveVertex37.out" "polyMoveVertex38.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex38.mp";
connectAttr "polyMoveVertex38.out" "polyMoveVertex39.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex39.mp";
connectAttr "polyMoveVertex39.out" "polyMoveVertex40.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex40.mp";
connectAttr "polyMoveVertex40.out" "polyMoveVertex41.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex41.mp";
connectAttr "polyMoveVertex41.out" "polyMoveVertex42.ip";
connectAttr "StockEmbossedBookbindersClothBenchShape.wm" "polyMoveVertex42.mp";
connectAttr "StockEmbossedBookbindersClothSection.ocr" "StockEmbossedBookbindersClothReading.i1x"
		;
connectAttr "StockEmbossedBookbindersClothScatter.ocr" "StockEmbossedBookbindersClothReading.i1y"
		;
connectAttr "StockNeedlepointCanvasFormationChart.o" "StockNeedlepointCanvasFormation.uv"
		;
connectAttr "StockNeedlepointCanvasFormationChart.ofs" "StockNeedlepointCanvasFormation.fs"
		;
connectAttr "StockNeedlepointCanvasStriationChart.o" "StockNeedlepointCanvasStriation.uv"
		;
connectAttr "StockNeedlepointCanvasStriationChart.ofs" "StockNeedlepointCanvasStriation.fs"
		;
connectAttr "StockNeedlepointCanvasFibreTipsChart.o" "StockNeedlepointCanvasFibreTips.uv"
		;
connectAttr "StockNeedlepointCanvasFibreTipsChart.ofs" "StockNeedlepointCanvasFibreTips.fs"
		;
connectAttr "StockNeedlepointCanvasLoomEndSpacing.o" "StockNeedlepointCanvasLoomEnd.uv"
		;
connectAttr "StockNeedlepointCanvasLoomEndSpacing.ofs" "StockNeedlepointCanvasLoomEnd.fs"
		;
connectAttr "StockNeedlepointCanvasLoomPickSpacing.o" "StockNeedlepointCanvasLoomPick.uv"
		;
connectAttr "StockNeedlepointCanvasLoomPickSpacing.ofs" "StockNeedlepointCanvasLoomPick.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift0Spacing.o" "StockNeedlepointCanvasTwillLift0.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift0Spacing.ofs" "StockNeedlepointCanvasTwillLift0.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift1Spacing.o" "StockNeedlepointCanvasTwillLift1.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift1Spacing.ofs" "StockNeedlepointCanvasTwillLift1.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift2Spacing.o" "StockNeedlepointCanvasTwillLift2.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift2Spacing.ofs" "StockNeedlepointCanvasTwillLift2.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift3Spacing.o" "StockNeedlepointCanvasTwillLift3.uv"
		;
connectAttr "StockNeedlepointCanvasTwillLift3Spacing.ofs" "StockNeedlepointCanvasTwillLift3.fs"
		;
connectAttr "StockNeedlepointCanvasTwillShuttleSpacing.o" "StockNeedlepointCanvasTwillShuttle.uv"
		;
connectAttr "StockNeedlepointCanvasTwillShuttleSpacing.ofs" "StockNeedlepointCanvasTwillShuttle.fs"
		;
connectAttr "StockNeedlepointCanvasTwillLift0.oc" "StockNeedlepointCanvasTwillShuttle.cel[0].ec"
		;
connectAttr "StockNeedlepointCanvasTwillLift1.oc" "StockNeedlepointCanvasTwillShuttle.cel[1].ec"
		;
connectAttr "StockNeedlepointCanvasTwillLift2.oc" "StockNeedlepointCanvasTwillShuttle.cel[2].ec"
		;
connectAttr "StockNeedlepointCanvasTwillLift3.oc" "StockNeedlepointCanvasTwillShuttle.cel[3].ec"
		;
connectAttr "StockNeedlepointCanvasLoomEnd.ocr" "StockNeedlepointCanvasFloat.c1r"
		;
connectAttr "StockNeedlepointCanvasLoomPick.ocr" "StockNeedlepointCanvasFloat.c2r"
		;
connectAttr "StockNeedlepointCanvasTwillShuttle.ocr" "StockNeedlepointCanvasFloat.b"
		;
connectAttr "StockNeedlepointCanvasThread0.o" "StockNeedlepointCanvasThread.i1[0]"
		;
connectAttr "StockNeedlepointCanvasThread1.o" "StockNeedlepointCanvasThread.i1[1]"
		;
connectAttr "StockNeedlepointCanvasFloat.opr" "StockNeedlepointCanvasThread0.i1"
		;
connectAttr "StockNeedlepointCanvasFibreTips.ocr" "StockNeedlepointCanvasThread1.i1"
		;
connectAttr "StockNeedlepointCanvasWarpSpacing.o" "StockNeedlepointCanvasWarp.uv"
		;
connectAttr "StockNeedlepointCanvasWarpSpacing.ofs" "StockNeedlepointCanvasWarp.fs"
		;
connectAttr "StockNeedlepointCanvasFillSpacing.o" "StockNeedlepointCanvasFill.uv"
		;
connectAttr "StockNeedlepointCanvasFillSpacing.ofs" "StockNeedlepointCanvasFill.fs"
		;
connectAttr "StockNeedlepointCanvasPatternLift0Spacing.o" "StockNeedlepointCanvasPatternLift0.uv"
		;
connectAttr "StockNeedlepointCanvasPatternLift0Spacing.ofs" "StockNeedlepointCanvasPatternLift0.fs"
		;
connectAttr "StockNeedlepointCanvasPatternLift1Spacing.o" "StockNeedlepointCanvasPatternLift1.uv"
		;
connectAttr "StockNeedlepointCanvasPatternLift1Spacing.ofs" "StockNeedlepointCanvasPatternLift1.fs"
		;
connectAttr "StockNeedlepointCanvasPatternShuttleSpacing.o" "StockNeedlepointCanvasPatternShuttle.uv"
		;
connectAttr "StockNeedlepointCanvasPatternShuttleSpacing.ofs" "StockNeedlepointCanvasPatternShuttle.fs"
		;
connectAttr "StockNeedlepointCanvasPatternLift0.oc" "StockNeedlepointCanvasPatternShuttle.cel[0].ec"
		;
connectAttr "StockNeedlepointCanvasPatternLift1.oc" "StockNeedlepointCanvasPatternShuttle.cel[1].ec"
		;
connectAttr "StockNeedlepointCanvasWarp.ocr" "StockNeedlepointCanvasFloatRow.c1r"
		;
connectAttr "StockNeedlepointCanvasFill.ocr" "StockNeedlepointCanvasFloatRow.c2r"
		;
connectAttr "StockNeedlepointCanvasPatternShuttle.ocr" "StockNeedlepointCanvasFloatRow.b"
		;
connectAttr "StockNeedlepointCanvasEmbossSpacing.o" "StockNeedlepointCanvasEmboss.uv"
		;
connectAttr "StockNeedlepointCanvasEmbossSpacing.ofs" "StockNeedlepointCanvasEmboss.fs"
		;
connectAttr "StockNeedlepointCanvasCrossed0.o" "StockNeedlepointCanvasCrossed.i1[0]"
		;
connectAttr "StockNeedlepointCanvasCrossed1.o" "StockNeedlepointCanvasCrossed.i1[1]"
		;
connectAttr "StockNeedlepointCanvasWarp.ocr" "StockNeedlepointCanvasCrossed0.i1"
		;
connectAttr "StockNeedlepointCanvasFill.ocr" "StockNeedlepointCanvasCrossed1.i1"
		;
connectAttr "StockNeedlepointCanvasPaired0.o" "StockNeedlepointCanvasPaired.i1[0]"
		;
connectAttr "StockNeedlepointCanvasPaired1.o" "StockNeedlepointCanvasPaired.i1[1]"
		;
connectAttr "StockNeedlepointCanvasFloatRow.opr" "StockNeedlepointCanvasPaired0.i1"
		;
connectAttr "StockNeedlepointCanvasCrossed.o1" "StockNeedlepointCanvasPaired1.i1"
		;
connectAttr "StockNeedlepointCanvasImpression0.o" "StockNeedlepointCanvasImpression.i1[0]"
		;
connectAttr "StockNeedlepointCanvasImpression1.o" "StockNeedlepointCanvasImpression.i1[1]"
		;
connectAttr "StockNeedlepointCanvasImpression2.o" "StockNeedlepointCanvasImpression.i1[2]"
		;
connectAttr "StockNeedlepointCanvasImpression3.o" "StockNeedlepointCanvasImpression.i1[3]"
		;
connectAttr "StockNeedlepointCanvasFloatRow.opr" "StockNeedlepointCanvasImpression0.i1"
		;
connectAttr "StockNeedlepointCanvasFormation.ocr" "StockNeedlepointCanvasImpression1.i1"
		;
connectAttr "StockNeedlepointCanvasStriation.ocr" "StockNeedlepointCanvasImpression2.i1"
		;
connectAttr "StockNeedlepointCanvasThread.o1" "StockNeedlepointCanvasImpression3.i1"
		;
connectAttr "StockNeedlepointCanvasContact0.o" "StockNeedlepointCanvasContact.i1[0]"
		;
connectAttr "StockNeedlepointCanvasContact1.o" "StockNeedlepointCanvasContact.i1[1]"
		;
connectAttr "StockNeedlepointCanvasContact2.o" "StockNeedlepointCanvasContact.i1[2]"
		;
connectAttr "StockNeedlepointCanvasContact3.o" "StockNeedlepointCanvasContact.i1[3]"
		;
connectAttr "StockNeedlepointCanvasPaired.o1" "StockNeedlepointCanvasContact0.i1"
		;
connectAttr "StockNeedlepointCanvasStriation.ocr" "StockNeedlepointCanvasContact1.i1"
		;
connectAttr "StockNeedlepointCanvasThread.o1" "StockNeedlepointCanvasContact2.i1"
		;
connectAttr "StockNeedlepointCanvasFormation.ocr" "StockNeedlepointCanvasContact3.i1"
		;
connectAttr "StockNeedlepointCanvasSizing0.o" "StockNeedlepointCanvasSizing.i1[0]"
		;
connectAttr "StockNeedlepointCanvasSizing1.o" "StockNeedlepointCanvasSizing.i1[1]"
		;
connectAttr "StockNeedlepointCanvasSizing2.o" "StockNeedlepointCanvasSizing.i1[2]"
		;
connectAttr "StockNeedlepointCanvasSizing3.o" "StockNeedlepointCanvasSizing.i1[3]"
		;
connectAttr "StockNeedlepointCanvasFill.ocr" "StockNeedlepointCanvasSizing0.i1";
connectAttr "StockNeedlepointCanvasThread.o1" "StockNeedlepointCanvasSizing1.i1"
		;
connectAttr "StockNeedlepointCanvasFormation.ocr" "StockNeedlepointCanvasSizing2.i1"
		;
connectAttr "StockNeedlepointCanvasStriation.ocr" "StockNeedlepointCanvasSizing3.i1"
		;
connectAttr "StockNeedlepointCanvasImpression.o1" "StockNeedlepointCanvasPigment.v"
		;
connectAttr "StockNeedlepointCanvasSizing.o1" "StockNeedlepointCanvasScatter.v";
connectAttr "StockNeedlepointCanvasContact.o1" "StockNeedlepointCanvasSection.v"
		;
connectAttr "StockNeedlepointCanvasCrossed.o1" "StockNeedlepointCanvasOpacity.v"
		;
connectAttr "StockNeedlepointCanvasSection.ocr" "StockNeedlepointCanvasStrike.bv"
		;
connectAttr "StockNeedlepointCanvasPigment.oc" "StockNeedlepointCanvas.base_color"
		;
connectAttr "StockNeedlepointCanvasScatter.ocr" "StockNeedlepointCanvas.specular_roughness"
		;
connectAttr "StockNeedlepointCanvasStrike.o" "StockNeedlepointCanvas.n";
connectAttr "StockNeedlepointCanvasOpacity.oc" "StockNeedlepointCanvas.opacity";
connectAttr "StockNeedlepointCanvas.out" "StockNeedlepointCanvasSG.ss";
connectAttr "StockNeedlepointCanvasBenchShape.iog" "StockNeedlepointCanvasSG.dsm"
		 -na;
connectAttr "StockNeedlepointCanvasSG.msg" "materialInfo13.sg";
connectAttr "StockNeedlepointCanvas.widthCm" "polyPlane13.w";
connectAttr "StockNeedlepointCanvas.heightCm" "polyPlane13.h";
connectAttr "polyPlane13.out" "polyMoveVertex43.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex43.mp";
connectAttr "polyMoveVertex43.out" "polyMoveVertex44.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex44.mp";
connectAttr "polyMoveVertex44.out" "polyMoveVertex45.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex45.mp";
connectAttr "polyMoveVertex45.out" "polyMoveVertex46.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex46.mp";
connectAttr "polyMoveVertex46.out" "polyMoveVertex47.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex47.mp";
connectAttr "polyMoveVertex47.out" "polyMoveVertex48.ip";
connectAttr "StockNeedlepointCanvasBenchShape.wm" "polyMoveVertex48.mp";
connectAttr "StockNeedlepointCanvasSection.ocr" "StockNeedlepointCanvasReading.i1x"
		;
connectAttr "StockNeedlepointCanvasScatter.ocr" "StockNeedlepointCanvasReading.i1y"
		;
connectAttr "StockNeedlepointCanvasOpacity.ocr" "StockNeedlepointCanvasReading.i1z"
		;
connectAttr "StockBerlinWoolWorkFormationChart.o" "StockBerlinWoolWorkFormation.uv"
		;
connectAttr "StockBerlinWoolWorkFormationChart.ofs" "StockBerlinWoolWorkFormation.fs"
		;
connectAttr "StockBerlinWoolWorkStriationChart.o" "StockBerlinWoolWorkStriation.uv"
		;
connectAttr "StockBerlinWoolWorkStriationChart.ofs" "StockBerlinWoolWorkStriation.fs"
		;
connectAttr "StockBerlinWoolWorkFibreTipsChart.o" "StockBerlinWoolWorkFibreTips.uv"
		;
connectAttr "StockBerlinWoolWorkFibreTipsChart.ofs" "StockBerlinWoolWorkFibreTips.fs"
		;
connectAttr "StockBerlinWoolWorkGuardHairSpacing.o" "StockBerlinWoolWorkGuardHair.uv"
		;
connectAttr "StockBerlinWoolWorkGuardHairSpacing.ofs" "StockBerlinWoolWorkGuardHair.fs"
		;
connectAttr "StockBerlinWoolWorkUndercoatChart.o" "StockBerlinWoolWorkUndercoat.uv"
		;
connectAttr "StockBerlinWoolWorkUndercoatChart.ofs" "StockBerlinWoolWorkUndercoat.fs"
		;
connectAttr "StockBerlinWoolWorkPoints0.o" "StockBerlinWoolWorkPoints.i1[0]";
connectAttr "StockBerlinWoolWorkPoints1.o" "StockBerlinWoolWorkPoints.i1[1]";
connectAttr "StockBerlinWoolWorkGuardHair.ocr" "StockBerlinWoolWorkPoints0.i1";
connectAttr "StockBerlinWoolWorkFibreTips.ocr" "StockBerlinWoolWorkPoints1.i1";
connectAttr "StockBerlinWoolWorkPoints.o1" "StockBerlinWoolWorkCombDirection.c1r"
		;
connectAttr "StockBerlinWoolWorkUndercoat.ocr" "StockBerlinWoolWorkCombDirection.c2r"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkCombDirection.b"
		;
connectAttr "StockBerlinWoolWorkWarpSpacing.o" "StockBerlinWoolWorkWarp.uv";
connectAttr "StockBerlinWoolWorkWarpSpacing.ofs" "StockBerlinWoolWorkWarp.fs";
connectAttr "StockBerlinWoolWorkFillSpacing.o" "StockBerlinWoolWorkFill.uv";
connectAttr "StockBerlinWoolWorkFillSpacing.ofs" "StockBerlinWoolWorkFill.fs";
connectAttr "StockBerlinWoolWorkPatternLift0Spacing.o" "StockBerlinWoolWorkPatternLift0.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift0Spacing.ofs" "StockBerlinWoolWorkPatternLift0.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift1Spacing.o" "StockBerlinWoolWorkPatternLift1.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift1Spacing.ofs" "StockBerlinWoolWorkPatternLift1.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift2Spacing.o" "StockBerlinWoolWorkPatternLift2.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift2Spacing.ofs" "StockBerlinWoolWorkPatternLift2.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift3Spacing.o" "StockBerlinWoolWorkPatternLift3.uv"
		;
connectAttr "StockBerlinWoolWorkPatternLift3Spacing.ofs" "StockBerlinWoolWorkPatternLift3.fs"
		;
connectAttr "StockBerlinWoolWorkPatternShuttleSpacing.o" "StockBerlinWoolWorkPatternShuttle.uv"
		;
connectAttr "StockBerlinWoolWorkPatternShuttleSpacing.ofs" "StockBerlinWoolWorkPatternShuttle.fs"
		;
connectAttr "StockBerlinWoolWorkPatternLift0.oc" "StockBerlinWoolWorkPatternShuttle.cel[0].ec"
		;
connectAttr "StockBerlinWoolWorkPatternLift1.oc" "StockBerlinWoolWorkPatternShuttle.cel[1].ec"
		;
connectAttr "StockBerlinWoolWorkPatternLift2.oc" "StockBerlinWoolWorkPatternShuttle.cel[2].ec"
		;
connectAttr "StockBerlinWoolWorkPatternLift3.oc" "StockBerlinWoolWorkPatternShuttle.cel[3].ec"
		;
connectAttr "StockBerlinWoolWorkWarp.ocr" "StockBerlinWoolWorkFloatRow.c1r";
connectAttr "StockBerlinWoolWorkFill.ocr" "StockBerlinWoolWorkFloatRow.c2r";
connectAttr "StockBerlinWoolWorkPatternShuttle.ocr" "StockBerlinWoolWorkFloatRow.b"
		;
connectAttr "StockBerlinWoolWorkEmbossSpacing.o" "StockBerlinWoolWorkEmboss.uv";
connectAttr "StockBerlinWoolWorkEmbossSpacing.ofs" "StockBerlinWoolWorkEmboss.fs"
		;
connectAttr "StockBerlinWoolWorkTentLoopSpacing.o" "StockBerlinWoolWorkTentLoop.uv"
		;
connectAttr "StockBerlinWoolWorkTentLoopSpacing.ofs" "StockBerlinWoolWorkTentLoop.fs"
		;
connectAttr "StockBerlinWoolWorkNeedle0.o" "StockBerlinWoolWorkNeedle.i1[0]";
connectAttr "StockBerlinWoolWorkNeedle1.o" "StockBerlinWoolWorkNeedle.i1[1]";
connectAttr "StockBerlinWoolWorkEmboss.ocr" "StockBerlinWoolWorkNeedle0.i1";
connectAttr "StockBerlinWoolWorkTentLoop.ocr" "StockBerlinWoolWorkNeedle1.i1";
connectAttr "StockBerlinWoolWorkFloatRow.opr" "StockBerlinWoolWorkWoolColour.c1r"
		;
connectAttr "StockBerlinWoolWorkTentLoop.ocr" "StockBerlinWoolWorkWoolColour.c2r"
		;
connectAttr "StockBerlinWoolWorkPatternShuttle.ocr" "StockBerlinWoolWorkWoolColour.b"
		;
connectAttr "StockBerlinWoolWorkNeedle.o1" "StockBerlinWoolWorkSloping.c1r";
connectAttr "StockBerlinWoolWorkFloatRow.opr" "StockBerlinWoolWorkSloping.c2r";
connectAttr "StockBerlinWoolWorkWarp.ocr" "StockBerlinWoolWorkSloping.b";
connectAttr "StockBerlinWoolWorkImpression0.o" "StockBerlinWoolWorkImpression.i1[0]"
		;
connectAttr "StockBerlinWoolWorkImpression1.o" "StockBerlinWoolWorkImpression.i1[1]"
		;
connectAttr "StockBerlinWoolWorkImpression2.o" "StockBerlinWoolWorkImpression.i1[2]"
		;
connectAttr "StockBerlinWoolWorkImpression3.o" "StockBerlinWoolWorkImpression.i1[3]"
		;
connectAttr "StockBerlinWoolWorkWoolColour.opr" "StockBerlinWoolWorkImpression0.i1"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkImpression1.i1"
		;
connectAttr "StockBerlinWoolWorkStriation.ocr" "StockBerlinWoolWorkImpression2.i1"
		;
connectAttr "StockBerlinWoolWorkCombDirection.opr" "StockBerlinWoolWorkImpression3.i1"
		;
connectAttr "StockBerlinWoolWorkContact0.o" "StockBerlinWoolWorkContact.i1[0]";
connectAttr "StockBerlinWoolWorkContact1.o" "StockBerlinWoolWorkContact.i1[1]";
connectAttr "StockBerlinWoolWorkContact2.o" "StockBerlinWoolWorkContact.i1[2]";
connectAttr "StockBerlinWoolWorkContact3.o" "StockBerlinWoolWorkContact.i1[3]";
connectAttr "StockBerlinWoolWorkSloping.opr" "StockBerlinWoolWorkContact0.i1";
connectAttr "StockBerlinWoolWorkStriation.ocr" "StockBerlinWoolWorkContact1.i1";
connectAttr "StockBerlinWoolWorkCombDirection.opr" "StockBerlinWoolWorkContact2.i1"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkContact3.i1";
connectAttr "StockBerlinWoolWorkSizing0.o" "StockBerlinWoolWorkSizing.i1[0]";
connectAttr "StockBerlinWoolWorkSizing1.o" "StockBerlinWoolWorkSizing.i1[1]";
connectAttr "StockBerlinWoolWorkSizing2.o" "StockBerlinWoolWorkSizing.i1[2]";
connectAttr "StockBerlinWoolWorkSizing3.o" "StockBerlinWoolWorkSizing.i1[3]";
connectAttr "StockBerlinWoolWorkEmboss.ocr" "StockBerlinWoolWorkSizing0.i1";
connectAttr "StockBerlinWoolWorkCombDirection.opr" "StockBerlinWoolWorkSizing1.i1"
		;
connectAttr "StockBerlinWoolWorkFormation.ocr" "StockBerlinWoolWorkSizing2.i1";
connectAttr "StockBerlinWoolWorkStriation.ocr" "StockBerlinWoolWorkSizing3.i1";
connectAttr "StockBerlinWoolWorkImpression.o1" "StockBerlinWoolWorkPigment.v";
connectAttr "StockBerlinWoolWorkSizing.o1" "StockBerlinWoolWorkScatter.v";
connectAttr "StockBerlinWoolWorkContact.o1" "StockBerlinWoolWorkSection.v";
connectAttr "StockBerlinWoolWorkSection.ocr" "StockBerlinWoolWorkStrike.bv";
connectAttr "StockBerlinWoolWorkPigment.oc" "StockBerlinWoolWork.base_color";
connectAttr "StockBerlinWoolWorkScatter.ocr" "StockBerlinWoolWork.specular_roughness"
		;
connectAttr "StockBerlinWoolWorkStrike.o" "StockBerlinWoolWork.n";
connectAttr "StockBerlinWoolWork.out" "StockBerlinWoolWorkSG.ss";
connectAttr "StockBerlinWoolWorkBenchShape.iog" "StockBerlinWoolWorkSG.dsm" -na;
connectAttr "StockBerlinWoolWorkSG.msg" "materialInfo14.sg";
connectAttr "StockBerlinWoolWork.widthCm" "polyPlane14.w";
connectAttr "StockBerlinWoolWork.heightCm" "polyPlane14.h";
connectAttr "polyPlane14.out" "polyMoveVertex49.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex49.mp";
connectAttr "polyMoveVertex49.out" "polyMoveVertex50.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex50.mp";
connectAttr "polyMoveVertex50.out" "polyMoveVertex51.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex51.mp";
connectAttr "polyMoveVertex51.out" "polyMoveVertex52.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex52.mp";
connectAttr "polyMoveVertex52.out" "polyMoveVertex53.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex53.mp";
connectAttr "polyMoveVertex53.out" "polyMoveVertex54.ip";
connectAttr "StockBerlinWoolWorkBenchShape.wm" "polyMoveVertex54.mp";
connectAttr "StockBerlinWoolWorkSection.ocr" "StockBerlinWoolWorkReading.i1x";
connectAttr "StockBerlinWoolWorkScatter.ocr" "StockBerlinWoolWorkReading.i1y";
connectAttr "StockGuipureInsertionFormationChart.o" "StockGuipureInsertionFormation.uv"
		;
connectAttr "StockGuipureInsertionFormationChart.ofs" "StockGuipureInsertionFormation.fs"
		;
connectAttr "StockGuipureInsertionStriationChart.o" "StockGuipureInsertionStriation.uv"
		;
connectAttr "StockGuipureInsertionStriationChart.ofs" "StockGuipureInsertionStriation.fs"
		;
connectAttr "StockGuipureInsertionFibreTipsChart.o" "StockGuipureInsertionFibreTips.uv"
		;
connectAttr "StockGuipureInsertionFibreTipsChart.ofs" "StockGuipureInsertionFibreTips.fs"
		;
connectAttr "StockGuipureInsertionLoomEndSpacing.o" "StockGuipureInsertionLoomEnd.uv"
		;
connectAttr "StockGuipureInsertionLoomEndSpacing.ofs" "StockGuipureInsertionLoomEnd.fs"
		;
connectAttr "StockGuipureInsertionLoomPickSpacing.o" "StockGuipureInsertionLoomPick.uv"
		;
connectAttr "StockGuipureInsertionLoomPickSpacing.ofs" "StockGuipureInsertionLoomPick.fs"
		;
connectAttr "StockGuipureInsertionTwillLift0Spacing.o" "StockGuipureInsertionTwillLift0.uv"
		;
connectAttr "StockGuipureInsertionTwillLift0Spacing.ofs" "StockGuipureInsertionTwillLift0.fs"
		;
connectAttr "StockGuipureInsertionTwillLift1Spacing.o" "StockGuipureInsertionTwillLift1.uv"
		;
connectAttr "StockGuipureInsertionTwillLift1Spacing.ofs" "StockGuipureInsertionTwillLift1.fs"
		;
connectAttr "StockGuipureInsertionTwillLift2Spacing.o" "StockGuipureInsertionTwillLift2.uv"
		;
connectAttr "StockGuipureInsertionTwillLift2Spacing.ofs" "StockGuipureInsertionTwillLift2.fs"
		;
connectAttr "StockGuipureInsertionTwillLift3Spacing.o" "StockGuipureInsertionTwillLift3.uv"
		;
connectAttr "StockGuipureInsertionTwillLift3Spacing.ofs" "StockGuipureInsertionTwillLift3.fs"
		;
connectAttr "StockGuipureInsertionTwillShuttleSpacing.o" "StockGuipureInsertionTwillShuttle.uv"
		;
connectAttr "StockGuipureInsertionTwillShuttleSpacing.ofs" "StockGuipureInsertionTwillShuttle.fs"
		;
connectAttr "StockGuipureInsertionTwillLift0.oc" "StockGuipureInsertionTwillShuttle.cel[0].ec"
		;
connectAttr "StockGuipureInsertionTwillLift1.oc" "StockGuipureInsertionTwillShuttle.cel[1].ec"
		;
connectAttr "StockGuipureInsertionTwillLift2.oc" "StockGuipureInsertionTwillShuttle.cel[2].ec"
		;
connectAttr "StockGuipureInsertionTwillLift3.oc" "StockGuipureInsertionTwillShuttle.cel[3].ec"
		;
connectAttr "StockGuipureInsertionLoomEnd.ocr" "StockGuipureInsertionFloat.c1r";
connectAttr "StockGuipureInsertionLoomPick.ocr" "StockGuipureInsertionFloat.c2r"
		;
connectAttr "StockGuipureInsertionTwillShuttle.ocr" "StockGuipureInsertionFloat.b"
		;
connectAttr "StockGuipureInsertionThread0.o" "StockGuipureInsertionThread.i1[0]"
		;
connectAttr "StockGuipureInsertionThread1.o" "StockGuipureInsertionThread.i1[1]"
		;
connectAttr "StockGuipureInsertionFloat.opr" "StockGuipureInsertionThread0.i1";
connectAttr "StockGuipureInsertionFibreTips.ocr" "StockGuipureInsertionThread1.i1"
		;
connectAttr "StockGuipureInsertionRingsSpacing.o" "StockGuipureInsertionRings.uv"
		;
connectAttr "StockGuipureInsertionRingsSpacing.ofs" "StockGuipureInsertionRings.fs"
		;
connectAttr "StockGuipureInsertionLoopsSpacing.o" "StockGuipureInsertionLoops.uv"
		;
connectAttr "StockGuipureInsertionLoopsSpacing.ofs" "StockGuipureInsertionLoops.fs"
		;
connectAttr "StockGuipureInsertionLinksSpacing.o" "StockGuipureInsertionLinks.uv"
		;
connectAttr "StockGuipureInsertionLinksSpacing.ofs" "StockGuipureInsertionLinks.fs"
		;
connectAttr "StockGuipureInsertionBridges0.o" "StockGuipureInsertionBridges.i1[0]"
		;
connectAttr "StockGuipureInsertionBridges1.o" "StockGuipureInsertionBridges.i1[1]"
		;
connectAttr "StockGuipureInsertionBridges2.o" "StockGuipureInsertionBridges.i1[2]"
		;
connectAttr "StockGuipureInsertionRings.ocr" "StockGuipureInsertionBridges0.i1";
connectAttr "StockGuipureInsertionLinks.ocr" "StockGuipureInsertionBridges1.i1";
connectAttr "StockGuipureInsertionLoops.ocr" "StockGuipureInsertionBridges2.i1";
connectAttr "StockGuipureInsertionLoops.ocr" "StockGuipureInsertionButtonhole.c1r"
		;
connectAttr "StockGuipureInsertionRings.ocr" "StockGuipureInsertionButtonhole.c2r"
		;
connectAttr "StockGuipureInsertionLinks.ocr" "StockGuipureInsertionButtonhole.b"
		;
connectAttr "StockGuipureInsertionImpression0.o" "StockGuipureInsertionImpression.i1[0]"
		;
connectAttr "StockGuipureInsertionImpression1.o" "StockGuipureInsertionImpression.i1[1]"
		;
connectAttr "StockGuipureInsertionImpression2.o" "StockGuipureInsertionImpression.i1[2]"
		;
connectAttr "StockGuipureInsertionImpression3.o" "StockGuipureInsertionImpression.i1[3]"
		;
connectAttr "StockGuipureInsertionRings.ocr" "StockGuipureInsertionImpression0.i1"
		;
connectAttr "StockGuipureInsertionFormation.ocr" "StockGuipureInsertionImpression1.i1"
		;
connectAttr "StockGuipureInsertionStriation.ocr" "StockGuipureInsertionImpression2.i1"
		;
connectAttr "StockGuipureInsertionThread.o1" "StockGuipureInsertionImpression3.i1"
		;
connectAttr "StockGuipureInsertionContact0.o" "StockGuipureInsertionContact.i1[0]"
		;
connectAttr "StockGuipureInsertionContact1.o" "StockGuipureInsertionContact.i1[1]"
		;
connectAttr "StockGuipureInsertionContact2.o" "StockGuipureInsertionContact.i1[2]"
		;
connectAttr "StockGuipureInsertionContact3.o" "StockGuipureInsertionContact.i1[3]"
		;
connectAttr "StockGuipureInsertionButtonhole.opr" "StockGuipureInsertionContact0.i1"
		;
connectAttr "StockGuipureInsertionStriation.ocr" "StockGuipureInsertionContact1.i1"
		;
connectAttr "StockGuipureInsertionThread.o1" "StockGuipureInsertionContact2.i1";
connectAttr "StockGuipureInsertionFormation.ocr" "StockGuipureInsertionContact3.i1"
		;
connectAttr "StockGuipureInsertionSizing0.o" "StockGuipureInsertionSizing.i1[0]"
		;
connectAttr "StockGuipureInsertionSizing1.o" "StockGuipureInsertionSizing.i1[1]"
		;
connectAttr "StockGuipureInsertionSizing2.o" "StockGuipureInsertionSizing.i1[2]"
		;
connectAttr "StockGuipureInsertionSizing3.o" "StockGuipureInsertionSizing.i1[3]"
		;
connectAttr "StockGuipureInsertionLinks.ocr" "StockGuipureInsertionSizing0.i1";
connectAttr "StockGuipureInsertionThread.o1" "StockGuipureInsertionSizing1.i1";
connectAttr "StockGuipureInsertionFormation.ocr" "StockGuipureInsertionSizing2.i1"
		;
connectAttr "StockGuipureInsertionStriation.ocr" "StockGuipureInsertionSizing3.i1"
		;
connectAttr "StockGuipureInsertionImpression.o1" "StockGuipureInsertionPigment.v"
		;
connectAttr "StockGuipureInsertionSizing.o1" "StockGuipureInsertionScatter.v";
connectAttr "StockGuipureInsertionContact.o1" "StockGuipureInsertionSection.v";
connectAttr "StockGuipureInsertionBridges.o1" "StockGuipureInsertionOpacity.v";
connectAttr "StockGuipureInsertionSection.ocr" "StockGuipureInsertionStrike.bv";
connectAttr "StockGuipureInsertionPigment.oc" "StockGuipureInsertion.base_color"
		;
connectAttr "StockGuipureInsertionScatter.ocr" "StockGuipureInsertion.specular_roughness"
		;
connectAttr "StockGuipureInsertionStrike.o" "StockGuipureInsertion.n";
connectAttr "StockGuipureInsertionOpacity.oc" "StockGuipureInsertion.opacity";
connectAttr "StockGuipureInsertion.out" "StockGuipureInsertionSG.ss";
connectAttr "StockGuipureInsertionBenchShape.iog" "StockGuipureInsertionSG.dsm" 
		-na;
connectAttr "StockGuipureInsertionSG.msg" "materialInfo15.sg";
connectAttr "StockGuipureInsertion.widthCm" "polyPlane15.w";
connectAttr "StockGuipureInsertion.heightCm" "polyPlane15.h";
connectAttr "polyPlane15.out" "polyMoveVertex55.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex55.mp";
connectAttr "polyMoveVertex55.out" "polyMoveVertex56.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex56.mp";
connectAttr "polyMoveVertex56.out" "polyMoveVertex57.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex57.mp";
connectAttr "polyMoveVertex57.out" "polyMoveVertex58.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex58.mp";
connectAttr "polyMoveVertex58.out" "polyMoveVertex59.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex59.mp";
connectAttr "polyMoveVertex59.out" "polyMoveVertex60.ip";
connectAttr "StockGuipureInsertionBenchShape.wm" "polyMoveVertex60.mp";
connectAttr "StockGuipureInsertionSection.ocr" "StockGuipureInsertionReading.i1x"
		;
connectAttr "StockGuipureInsertionScatter.ocr" "StockGuipureInsertionReading.i1y"
		;
connectAttr "StockGuipureInsertionOpacity.ocr" "StockGuipureInsertionReading.i1z"
		;
connectAttr "StockElasticBootGussetFormationChart.o" "StockElasticBootGussetFormation.uv"
		;
connectAttr "StockElasticBootGussetFormationChart.ofs" "StockElasticBootGussetFormation.fs"
		;
connectAttr "StockElasticBootGussetStriationChart.o" "StockElasticBootGussetStriation.uv"
		;
connectAttr "StockElasticBootGussetStriationChart.ofs" "StockElasticBootGussetStriation.fs"
		;
connectAttr "StockElasticBootGussetFibreTipsChart.o" "StockElasticBootGussetFibreTips.uv"
		;
connectAttr "StockElasticBootGussetFibreTipsChart.ofs" "StockElasticBootGussetFibreTips.fs"
		;
connectAttr "StockElasticBootGussetLoomEndSpacing.o" "StockElasticBootGussetLoomEnd.uv"
		;
connectAttr "StockElasticBootGussetLoomEndSpacing.ofs" "StockElasticBootGussetLoomEnd.fs"
		;
connectAttr "StockElasticBootGussetLoomPickSpacing.o" "StockElasticBootGussetLoomPick.uv"
		;
connectAttr "StockElasticBootGussetLoomPickSpacing.ofs" "StockElasticBootGussetLoomPick.fs"
		;
connectAttr "StockElasticBootGussetTwillLift0Spacing.o" "StockElasticBootGussetTwillLift0.uv"
		;
connectAttr "StockElasticBootGussetTwillLift0Spacing.ofs" "StockElasticBootGussetTwillLift0.fs"
		;
connectAttr "StockElasticBootGussetTwillLift1Spacing.o" "StockElasticBootGussetTwillLift1.uv"
		;
connectAttr "StockElasticBootGussetTwillLift1Spacing.ofs" "StockElasticBootGussetTwillLift1.fs"
		;
connectAttr "StockElasticBootGussetTwillLift2Spacing.o" "StockElasticBootGussetTwillLift2.uv"
		;
connectAttr "StockElasticBootGussetTwillLift2Spacing.ofs" "StockElasticBootGussetTwillLift2.fs"
		;
connectAttr "StockElasticBootGussetTwillLift3Spacing.o" "StockElasticBootGussetTwillLift3.uv"
		;
connectAttr "StockElasticBootGussetTwillLift3Spacing.ofs" "StockElasticBootGussetTwillLift3.fs"
		;
connectAttr "StockElasticBootGussetTwillShuttleSpacing.o" "StockElasticBootGussetTwillShuttle.uv"
		;
connectAttr "StockElasticBootGussetTwillShuttleSpacing.ofs" "StockElasticBootGussetTwillShuttle.fs"
		;
connectAttr "StockElasticBootGussetTwillLift0.oc" "StockElasticBootGussetTwillShuttle.cel[0].ec"
		;
connectAttr "StockElasticBootGussetTwillLift1.oc" "StockElasticBootGussetTwillShuttle.cel[1].ec"
		;
connectAttr "StockElasticBootGussetTwillLift2.oc" "StockElasticBootGussetTwillShuttle.cel[2].ec"
		;
connectAttr "StockElasticBootGussetTwillLift3.oc" "StockElasticBootGussetTwillShuttle.cel[3].ec"
		;
connectAttr "StockElasticBootGussetLoomEnd.ocr" "StockElasticBootGussetFloat.c1r"
		;
connectAttr "StockElasticBootGussetLoomPick.ocr" "StockElasticBootGussetFloat.c2r"
		;
connectAttr "StockElasticBootGussetTwillShuttle.ocr" "StockElasticBootGussetFloat.b"
		;
connectAttr "StockElasticBootGussetThread0.o" "StockElasticBootGussetThread.i1[0]"
		;
connectAttr "StockElasticBootGussetThread1.o" "StockElasticBootGussetThread.i1[1]"
		;
connectAttr "StockElasticBootGussetFloat.opr" "StockElasticBootGussetThread0.i1"
		;
connectAttr "StockElasticBootGussetFibreTips.ocr" "StockElasticBootGussetThread1.i1"
		;
connectAttr "StockElasticBootGussetWarpSpacing.o" "StockElasticBootGussetWarp.uv"
		;
connectAttr "StockElasticBootGussetWarpSpacing.ofs" "StockElasticBootGussetWarp.fs"
		;
connectAttr "StockElasticBootGussetFillSpacing.o" "StockElasticBootGussetFill.uv"
		;
connectAttr "StockElasticBootGussetFillSpacing.ofs" "StockElasticBootGussetFill.fs"
		;
connectAttr "StockElasticBootGussetPatternLift0Spacing.o" "StockElasticBootGussetPatternLift0.uv"
		;
connectAttr "StockElasticBootGussetPatternLift0Spacing.ofs" "StockElasticBootGussetPatternLift0.fs"
		;
connectAttr "StockElasticBootGussetPatternLift1Spacing.o" "StockElasticBootGussetPatternLift1.uv"
		;
connectAttr "StockElasticBootGussetPatternLift1Spacing.ofs" "StockElasticBootGussetPatternLift1.fs"
		;
connectAttr "StockElasticBootGussetPatternShuttleSpacing.o" "StockElasticBootGussetPatternShuttle.uv"
		;
connectAttr "StockElasticBootGussetPatternShuttleSpacing.ofs" "StockElasticBootGussetPatternShuttle.fs"
		;
connectAttr "StockElasticBootGussetPatternLift0.oc" "StockElasticBootGussetPatternShuttle.cel[0].ec"
		;
connectAttr "StockElasticBootGussetPatternLift1.oc" "StockElasticBootGussetPatternShuttle.cel[1].ec"
		;
connectAttr "StockElasticBootGussetWarp.ocr" "StockElasticBootGussetFloatRow.c1r"
		;
connectAttr "StockElasticBootGussetFill.ocr" "StockElasticBootGussetFloatRow.c2r"
		;
connectAttr "StockElasticBootGussetPatternShuttle.ocr" "StockElasticBootGussetFloatRow.b"
		;
connectAttr "StockElasticBootGussetEmbossSpacing.o" "StockElasticBootGussetEmboss.uv"
		;
connectAttr "StockElasticBootGussetEmbossSpacing.ofs" "StockElasticBootGussetEmboss.fs"
		;
connectAttr "StockElasticBootGussetElasticCoreSpacing.o" "StockElasticBootGussetElasticCore.uv"
		;
connectAttr "StockElasticBootGussetElasticCoreSpacing.ofs" "StockElasticBootGussetElasticCore.fs"
		;
connectAttr "StockElasticBootGussetElasticCore.ocr" "StockElasticBootGussetRubber.c1r"
		;
connectAttr "StockElasticBootGussetWarp.ocr" "StockElasticBootGussetRubber.c2r";
connectAttr "StockElasticBootGussetFill.ocr" "StockElasticBootGussetRubber.b";
connectAttr "StockElasticBootGussetGather0.o" "StockElasticBootGussetGather.i1[0]"
		;
connectAttr "StockElasticBootGussetGather1.o" "StockElasticBootGussetGather.i1[1]"
		;
connectAttr "StockElasticBootGussetElasticCore.ocr" "StockElasticBootGussetGather0.i1"
		;
connectAttr "StockElasticBootGussetFloatRow.opr" "StockElasticBootGussetGather1.i1"
		;
connectAttr "StockElasticBootGussetImpression0.o" "StockElasticBootGussetImpression.i1[0]"
		;
connectAttr "StockElasticBootGussetImpression1.o" "StockElasticBootGussetImpression.i1[1]"
		;
connectAttr "StockElasticBootGussetImpression2.o" "StockElasticBootGussetImpression.i1[2]"
		;
connectAttr "StockElasticBootGussetImpression3.o" "StockElasticBootGussetImpression.i1[3]"
		;
connectAttr "StockElasticBootGussetRubber.opr" "StockElasticBootGussetImpression0.i1"
		;
connectAttr "StockElasticBootGussetFormation.ocr" "StockElasticBootGussetImpression1.i1"
		;
connectAttr "StockElasticBootGussetStriation.ocr" "StockElasticBootGussetImpression2.i1"
		;
connectAttr "StockElasticBootGussetThread.o1" "StockElasticBootGussetImpression3.i1"
		;
connectAttr "StockElasticBootGussetContact0.o" "StockElasticBootGussetContact.i1[0]"
		;
connectAttr "StockElasticBootGussetContact1.o" "StockElasticBootGussetContact.i1[1]"
		;
connectAttr "StockElasticBootGussetContact2.o" "StockElasticBootGussetContact.i1[2]"
		;
connectAttr "StockElasticBootGussetContact3.o" "StockElasticBootGussetContact.i1[3]"
		;
connectAttr "StockElasticBootGussetGather.o1" "StockElasticBootGussetContact0.i1"
		;
connectAttr "StockElasticBootGussetStriation.ocr" "StockElasticBootGussetContact1.i1"
		;
connectAttr "StockElasticBootGussetThread.o1" "StockElasticBootGussetContact2.i1"
		;
connectAttr "StockElasticBootGussetFormation.ocr" "StockElasticBootGussetContact3.i1"
		;
connectAttr "StockElasticBootGussetSizing0.o" "StockElasticBootGussetSizing.i1[0]"
		;
connectAttr "StockElasticBootGussetSizing1.o" "StockElasticBootGussetSizing.i1[1]"
		;
connectAttr "StockElasticBootGussetSizing2.o" "StockElasticBootGussetSizing.i1[2]"
		;
connectAttr "StockElasticBootGussetSizing3.o" "StockElasticBootGussetSizing.i1[3]"
		;
connectAttr "StockElasticBootGussetElasticCore.ocr" "StockElasticBootGussetSizing0.i1"
		;
connectAttr "StockElasticBootGussetThread.o1" "StockElasticBootGussetSizing1.i1"
		;
connectAttr "StockElasticBootGussetFormation.ocr" "StockElasticBootGussetSizing2.i1"
		;
connectAttr "StockElasticBootGussetStriation.ocr" "StockElasticBootGussetSizing3.i1"
		;
connectAttr "StockElasticBootGussetImpression.o1" "StockElasticBootGussetPigment.v"
		;
connectAttr "StockElasticBootGussetSizing.o1" "StockElasticBootGussetScatter.v";
connectAttr "StockElasticBootGussetContact.o1" "StockElasticBootGussetSection.v"
		;
connectAttr "StockElasticBootGussetSection.ocr" "StockElasticBootGussetStrike.bv"
		;
connectAttr "StockElasticBootGussetPigment.oc" "StockElasticBootGusset.base_color"
		;
connectAttr "StockElasticBootGussetScatter.ocr" "StockElasticBootGusset.specular_roughness"
		;
connectAttr "StockElasticBootGussetStrike.o" "StockElasticBootGusset.n";
connectAttr "StockElasticBootGusset.out" "StockElasticBootGussetSG.ss";
connectAttr "StockElasticBootGussetBenchShape.iog" "StockElasticBootGussetSG.dsm"
		 -na;
connectAttr "StockElasticBootGussetSG.msg" "materialInfo16.sg";
connectAttr "StockElasticBootGusset.widthCm" "polyPlane16.w";
connectAttr "StockElasticBootGusset.heightCm" "polyPlane16.h";
connectAttr "polyPlane16.out" "polyMoveVertex61.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex61.mp";
connectAttr "polyMoveVertex61.out" "polyMoveVertex62.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex62.mp";
connectAttr "polyMoveVertex62.out" "polyMoveVertex63.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex63.mp";
connectAttr "polyMoveVertex63.out" "polyMoveVertex64.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex64.mp";
connectAttr "polyMoveVertex64.out" "polyMoveVertex65.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex65.mp";
connectAttr "polyMoveVertex65.out" "polyMoveVertex66.ip";
connectAttr "StockElasticBootGussetBenchShape.wm" "polyMoveVertex66.mp";
connectAttr "StockElasticBootGussetSection.ocr" "StockElasticBootGussetReading.i1x"
		;
connectAttr "StockElasticBootGussetScatter.ocr" "StockElasticBootGussetReading.i1y"
		;
connectAttr "StockFlockWallpaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockPrintedWallpaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockEmbossedPaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockLincrustaSG.pa" ":renderPartition.st" -na;
connectAttr "StockPaintedFloorclothSG.pa" ":renderPartition.st" -na;
connectAttr "StockKamptuliconSG.pa" ":renderPartition.st" -na;
connectAttr "StockLinoleumSG.pa" ":renderPartition.st" -na;
connectAttr "StockPulpReliefCeilingPaperSG.pa" ":renderPartition.st" -na;
connectAttr "StockImitationGiltLeatherHangingSG.pa" ":renderPartition.st" -na;
connectAttr "StockWoodgrainPaperHangingSG.pa" ":renderPartition.st" -na;
connectAttr "StockInlaidCorkFloorCoveringSG.pa" ":renderPartition.st" -na;
connectAttr "StockEmbossedBookbindersClothSG.pa" ":renderPartition.st" -na;
connectAttr "StockNeedlepointCanvasSG.pa" ":renderPartition.st" -na;
connectAttr "StockBerlinWoolWorkSG.pa" ":renderPartition.st" -na;
connectAttr "StockGuipureInsertionSG.pa" ":renderPartition.st" -na;
connectAttr "StockElasticBootGussetSG.pa" ":renderPartition.st" -na;
connectAttr "StockFlockWallpaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPrintedWallpaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockEmbossedPaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockLincrusta.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPaintedFloorcloth.msg" ":defaultShaderList1.s" -na;
connectAttr "StockKamptulicon.msg" ":defaultShaderList1.s" -na;
connectAttr "StockLinoleum.msg" ":defaultShaderList1.s" -na;
connectAttr "StockPulpReliefCeilingPaper.msg" ":defaultShaderList1.s" -na;
connectAttr "StockImitationGiltLeatherHanging.msg" ":defaultShaderList1.s" -na;
connectAttr "StockWoodgrainPaperHanging.msg" ":defaultShaderList1.s" -na;
connectAttr "StockInlaidCorkFloorCovering.msg" ":defaultShaderList1.s" -na;
connectAttr "StockEmbossedBookbindersCloth.msg" ":defaultShaderList1.s" -na;
connectAttr "StockNeedlepointCanvas.msg" ":defaultShaderList1.s" -na;
connectAttr "StockBerlinWoolWork.msg" ":defaultShaderList1.s" -na;
connectAttr "StockGuipureInsertion.msg" ":defaultShaderList1.s" -na;
connectAttr "StockElasticBootGusset.msg" ":defaultShaderList1.s" -na;
connectAttr "StockFlockWallpaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperPoints.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperPoints0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperPoints1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperOutlineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperButtonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperPetalSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockFlockWallpaperBudSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperLeaves.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperLeaves0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperLeaves1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperReedSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperSizeBlock.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperSizeBlock0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperSizeBlock1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperSizeBlock2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperSizeBlock3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperCutNap.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperCutNap0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperCutNap1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperWoolTips.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperImpression0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperImpression1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperImpression2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperImpression3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockFlockWallpaperContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockFlockWallpaperSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockFlockWallpaperReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPrintedWallpaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperOutlineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperButtonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperPetalSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperBudSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperLeaves.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperLeaves0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperLeaves1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperReedSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperThirdPetalSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperDrawing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperDrawing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperDrawing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperDrawing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperDrawing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperKeyColour.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPrintedWallpaperInkFilm.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperInkFilm0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperInkFilm1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPrintedWallpaperContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPrintedWallpaperReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperShortFibre.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperShortFibre0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperShortFibre1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperShortFibre2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperOutlineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperButtonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedPaperPetalSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockEmbossedPaperBudSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperLeaves.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperLeaves0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperLeaves1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperReedSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperPress.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperPress0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperPress1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperPress2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperImpression3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockEmbossedPaperContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockEmbossedPaperReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaFormationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaStriationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaFibreTipsChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaCrushedDustChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockLincrustaFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaOutlineSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaButtonSpacing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLincrustaPetalSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaBudSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeaves.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeaves0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaLeaves1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaReedSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSouthSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaNorthSpacing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaQuatrefoil.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaQuatrefoil0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaQuatrefoil1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaQuatrefoil2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRaisedPanel.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRaisedPanel0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRaisedPanel1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRaisedPanel2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaRaisedPanel3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlaze.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlaze0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaGlaze1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaImpression3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLincrustaReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPaintedFloorclothFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothFloat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothMosaicSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothToolSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothInsertSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothBlock.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothBlock0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothBlock1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothBlock2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCanvas.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCanvas0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothCanvas1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPaintedFloorclothContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockPaintedFloorclothSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockPaintedFloorclothReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconFormationChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockKamptuliconStriationChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockKamptuliconFibreTipsChart.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockKamptuliconCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockKamptuliconFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconPressedCorkChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockKamptuliconBlend.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconBlend0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconBlend1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconRolledMix.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconImpression0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconImpression1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconImpression2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconImpression3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockKamptuliconContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockKamptuliconReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumFormationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumStriationChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumFibreTipsChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumCrushedDustChart.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockLinoleumFines.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumCalenderChart.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumMarbling.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumDrawn.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumDrawn0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumDrawn1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumImpression3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumContact3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockLinoleumReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockPulpReliefCeilingPaperFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperOutlineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperButtonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperPetalSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperBudSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperLeaves.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperLeaves0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperLeaves1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperReedSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperMouldSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCarving.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCarving0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCarving1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperCarving2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperPressing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockPulpReliefCeilingPaperReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingOutlineSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingButtonSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingPetalSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingBudSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeaves.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeaves0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingLeaves1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingReedSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingChainSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingGiltBand.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingGiltBand0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingGiltBand1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingGiltBand2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingGiltBand3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingBronze.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockImitationGiltLeatherHangingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingFeltSideChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingShortFibre2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingGroundSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingRaysChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingComb.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockWoodgrainPaperHangingRoller.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingRoller0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingRoller1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockWoodgrainPaperHangingReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringCrushedDustChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFines.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringMosaicSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringToolSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringInsertSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringBlock.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringBlock0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringBlock1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringBlock2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringCorkMix.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringPressedGranules2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFloat.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothThread.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothThread0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothThread1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothWarpSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFillSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothFloatRow.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothCloth.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothCloth0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothCloth1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothStamp.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothContact3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothSizing3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothStrike.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockEmbossedBookbindersClothReading.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFloat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasWarpSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFillSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasFloatRow.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasCrossed.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasCrossed0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasCrossed1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasPaired.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasPaired0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasPaired1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockNeedlepointCanvasContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockNeedlepointCanvasSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockNeedlepointCanvasReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkGuardHairSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkUndercoatChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPoints.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkPoints0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkPoints1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkCombDirection.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkWarpSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkFillSpacing.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkFloatRow.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkTentLoopSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockBerlinWoolWorkNeedle.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkNeedle0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkNeedle1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkWoolColour.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkSloping.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkImpression.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkImpression0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkImpression1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkImpression2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkImpression3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockBerlinWoolWorkContact.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockBerlinWoolWorkSizing.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing0.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing1.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing2.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkSizing3.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkStrike.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockBerlinWoolWorkReading.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGuipureInsertionFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionFloat.msg" ":defaultRenderUtilityList1.u" -na;
connectAttr "StockGuipureInsertionThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionRingsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLoopsSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionLinksSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionBridges.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionBridges0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionBridges1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionBridges2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionButtonhole.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockGuipureInsertionContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionContact3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockGuipureInsertionReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetFormationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetStriationChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFibreTipsChart.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetLoomEndSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetLoomPickSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift2Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillLift3Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetTwillShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFloat.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetThread.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetThread0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetThread1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetWarpSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFillSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetPatternLift0Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetPatternLift1Spacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetPatternShuttleSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetFloatRow.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetEmbossSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetElasticCoreSpacing.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetRubber.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetGather.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetGather0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetGather1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetImpression.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression0.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression1.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression2.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetImpression3.msg" ":defaultRenderUtilityList1.u"
		 -na;
connectAttr "StockElasticBootGussetContact.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetContact0.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetContact1.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetContact2.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetContact3.msg" ":defaultRenderUtilityList1.u" 
		-na;
connectAttr "StockElasticBootGussetSizing.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing0.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing1.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing2.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetSizing3.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetStrike.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "StockElasticBootGussetReading.msg" ":defaultRenderUtilityList1.u" -na
		;
connectAttr "defaultRenderLayer.msg" ":defaultRenderingList1.r" -na;
connectAttr "StockFlockWallpaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperGuardHair.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperUndercoat.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperOutline.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperButton.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperPetal.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperReed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperGlueBed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockFlockWallpaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperOutline.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperButton.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperPetal.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperReed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperThirdPetal.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperGroundBlock.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPrintedWallpaperKeyBlock.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPrintedWallpaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFeltSide.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperFibreEnds.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperOutline.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperButton.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperPetal.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperReed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockEmbossedPaperSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaCrushedDust.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaMineralEdges.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaOutline.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaButton.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaPetal.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaReed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaSouth.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaNorth.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaRelief.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLincrustaSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothTwillLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillLift2.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillLift3.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPaintedFloorclothMosaic.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothTool.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothInsert.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothBorder.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPaintedFloorclothSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconCrushedDust.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconMineralEdges.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconRubber.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconPressedCork.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconCorkCut.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockKamptuliconSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumCrushedDust.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumMineralEdges.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumCalender.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumGranulate.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockLinoleumSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperFeltSide.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockPulpReliefCeilingPaperFibreEnds.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockPulpReliefCeilingPaperOutline.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperButton.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperPetal.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperBud.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperReed.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockPulpReliefCeilingPaperMould.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockPulpReliefCeilingPaperSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockImitationGiltLeatherHangingFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingCrushedDust.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingMineralEdges.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingOutline.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingButton.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingPetal.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingBud.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockImitationGiltLeatherHangingReed.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingChain.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingStamp.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockImitationGiltLeatherHangingSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWoodgrainPaperHangingFormation.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingStriation.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingFibreTips.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingFeltSide.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingFibreEnds.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockWoodgrainPaperHangingGround.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingRays.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockWoodgrainPaperHangingPrintedRay.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockWoodgrainPaperHangingPigment.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingScatter.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockWoodgrainPaperHangingSection.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringCrushedDust.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringMineralEdges.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockInlaidCorkFloorCoveringMosaic.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringTool.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringInsert.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringBorder.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockInlaidCorkFloorCoveringPigment.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockInlaidCorkFloorCoveringScatter.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockInlaidCorkFloorCoveringSection.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockEmbossedBookbindersClothFormation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothStriation.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothFibreTips.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomEnd.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothLoomPick.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift2.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillLift3.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothTwillShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothWarp.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEmbossedBookbindersClothFill.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockEmbossedBookbindersClothPatternLift0.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternLift1.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothPatternShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothEmboss.msg" ":defaultTextureList1.tx" 
		-na;
connectAttr "StockEmbossedBookbindersClothPigment.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothScatter.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockEmbossedBookbindersClothSection.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockNeedlepointCanvasFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasTwillLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillLift2.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillLift3.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasWarp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasFill.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasPatternLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasPatternLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockNeedlepointCanvasPatternShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockNeedlepointCanvasEmboss.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockNeedlepointCanvasOpacity.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkGuardHair.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkUndercoat.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkWarp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkFill.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift2.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternLift3.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPatternShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockBerlinWoolWorkEmboss.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkTentLoop.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockBerlinWoolWorkSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift0.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift1.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift2.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillLift3.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockGuipureInsertionRings.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLoops.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionLinks.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionSection.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockGuipureInsertionOpacity.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetFormation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetStriation.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetFibreTips.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetLoomEnd.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetLoomPick.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetTwillLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillLift2.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillLift3.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetTwillShuttle.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetWarp.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetFill.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetPatternLift0.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetPatternLift1.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetPatternShuttle.msg" ":defaultTextureList1.tx"
		 -na;
connectAttr "StockElasticBootGussetEmboss.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetElasticCore.msg" ":defaultTextureList1.tx" -na
		;
connectAttr "StockElasticBootGussetPigment.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetScatter.msg" ":defaultTextureList1.tx" -na;
connectAttr "StockElasticBootGussetSection.msg" ":defaultTextureList1.tx" -na;
// End of Haberdashery.ma
