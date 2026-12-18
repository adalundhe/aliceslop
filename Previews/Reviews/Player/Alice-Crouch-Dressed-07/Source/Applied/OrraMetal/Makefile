OUT := Saved/OrraMetal
SOURCE := AliceSlop/Source/AliceSlop
OPTICS := AliceSlop/Shaders/Private
CXX := xcrun clang++
CXXFLAGS := -std=c++20 -O3 -Wall -Wextra -Werror -IOrraMetal/Engine/Compat -I$(SOURCE) -IOrraMetal -IOrraMetal/Engine/Core -IOrraMetal/Game -IOrraMetal/Game/City -IOrraMetal/Game/Environment -IArt -MMD -MP
OBJECTS := $(addprefix $(OUT)/,Nell.o Lids.o Groom.o City.o Cast.o Procession.o Players.o Mourners.o Deep.o Rig.o Physics.o Runtime.o)
FRAMEWORKS := -framework AppKit -framework GameController -framework Metal -framework MetalKit -framework CoreGraphics -framework ImageIO -framework QuartzCore -framework AVFAudio -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Accelerate
.PHONY: all
.NOTPARALLEL:
all: $(OUT)/Glass.metallib $(OUT)/SaintOrra

$(OUT)/Glass.metallib: OrraMetal/Engine/Render/PBR/Microfacet.h OrraMetal/Engine/Render/PBR/DiffuseExchange.h OrraMetal/Engine/Render/PostProcess/FiniteAperture.h OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.h OrraMetal/Game/Characters/Nell/ActorMicrostructure.h OrraMetal/Engine/Render/WaveOptics/Interface.h OrraMetal/Engine/Render/WaveOptics/GlintPolarizedVrs.h OrraMetal/Engine/Render/Visuals/AaaShadingModels.h OrraMetal/Engine/Render/Visuals/AaaShadingModels.metal OrraMetal/Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.h OrraMetal/Engine/Camera/CameraOptics.h OrraMetal/Engine/Camera/CameraOptics.metal OrraMetal/Engine/Camera/CinemaFrontier/MultiElementLensOptics.h OrraMetal/Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.h OrraMetal/Engine/Camera/CinemaFrontier/MultiElementLensOptics.metal OrraMetal/Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.metal OrraMetal/Game/Runtime/Shared.h OrraMetal/Engine/Render/TAA/CheckerboardTAA.h OrraMetal/Game/Characters/Nell/FilmTracks.h OrraMetal/Game/Characters/Nell/FineFibre.h OrraMetal/Game/Characters/Nell/TrimAnchor.h OrraMetal/Game/Characters/Nell/Furrow.h $(wildcard OrraMetal/Game/Graphs/Generated/*.metal) OrraMetal/Game/Characters/Garments/ClothSurface.h OrraMetal/Game/Characters/Nell/AxialSurface.h OrraMetal/Game/Characters/Garments/ThreadSurface.h OrraMetal/Game/Characters/Nell/MarkSite.h OrraMetal/Game/Characters/Nell/HandSkin.h OrraMetal/Game/Characters/Garments/SettingPose.h OrraMetal/Game/Characters/Nell/LidContact.h OrraMetal/Game/Characters/Nell/FaceFlex.h OrraMetal/Game/Enemies/ApplauseSkin.h OrraMetal/Game/Enemies/KilnSkin.h OrraMetal/Game/Enemies/KilnFinish.metal OrraMetal/Game/Characters/Garments/PalmarFinish.metal OrraMetal/Game/Characters/Nell/SkinFilm.metal OrraMetal/Game/Characters/Nell/IrisLight.metal OrraMetal/Game/Characters/Nell/Flesh.metal OrraMetal/Game/Enemies/FerrySkin.h OrraMetal/Game/Enemies/FerryFinish.metal OrraMetal/Game/Enemies/AshSites.h OrraMetal/Game/Enemies/AshSkin.h OrraMetal/Game/Enemies/AshFinish.metal OrraMetal/Game/Enemies/PillarSkin.h OrraMetal/Game/Enemies/VowSkin.h OrraMetal/Game/Enemies/VowFinish.metal OrraMetal/Game/Enemies/PillarFinish.metal OrraMetal/Game/Enemies/RookSkin.h OrraMetal/Game/Enemies/RookFinish.metal OrraMetal/Game/Enemies/GallerySkin.h OrraMetal/Game/Enemies/CourtSkin.h OrraMetal/Game/Enemies/CourtFinish.metal OrraMetal/Game/Characters/Nell/Tissue.hpp OrraMetal/Game/Characters/Nell/LoadSkin.h OrraMetal/Game/Characters/Nell/HairMotion.hpp OrraMetal/Game/Characters/Nell/StrandFrame.h OrraMetal/Game/Characters/Nell/RadialSurface.h OrraMetal/Game/Characters/Nell/Generated/NellScalpData.h OrraMetal/Game/Characters/Nell/NellScalp.h OrraMetal/Game/Characters/Nell/NellContact.h OrraMetal/Game/Characters/Nell/FaceSurface.h OrraMetal/Resources/Generated/NailContour.hpp OrraMetal/Game/Characters/Nell/NailPlate.h OrraMetal/Game/Characters/Nell/Temple.h OrraMetal/Game/Characters/Garments/FibreMotion.h $(OPTICS)/NellEyeOptics.ush $(OPTICS)/NellSkinOptics.ush OrraMetal/Game/Characters/Nell/Marks.metal OrraMetal/Game/Characters/Nell/History.metal OrraMetal/Game/Lighting/LayerHistory.h OrraMetal/Game/Lighting/LayerOrder.metal OrraMetal/Game/Lighting/Transport.h OrraMetal/Game/Lighting/Incandescence.h OrraMetal/Game/Lighting/Weather/OpticalRain.h OrraMetal/Game/Lighting/Atmosphere.metal OrraMetal/Game/Lighting/Bake/Bounce.h OrraMetal/Game/Lighting/Sky/Access.h OrraMetal/Game/Lighting/Sky/SkyField.metal OrraMetal/Game/Lighting/Fixture.h OrraMetal/Game/Lighting/Beam.h OrraMetal/Game/Physics/FluidFilter.h OrraMetal/Game/Physics/FluidGravity.h OrraMetal/Game/Physics/FluidMargin.h OrraMetal/Game/Physics/Fluid.metal OrraMetal/Game/Physics/SurfaceFrame.h OrraMetal/Game/Physics/SurfaceAtlas.h OrraMetal/Game/Physics/SurfaceDraw.h OrraMetal/Game/Physics/Surface.metal OrraMetal/Game/Visibility/GasVisibility.h OrraMetal/Game/Visibility/LightBins.hpp OrraMetal/Game/Lighting/Weather/Shelter.h OrraMetal/Game/Lighting/Storm.metal OrraMetal/Game/City/StreetBed.h OrraMetal/Game/Environment/Fabrication.h OrraMetal/Environment/Coursing.h OrraMetal/Game/Environment/Laid.h OrraMetal/Engine/Materials/GrainCover.h OrraMetal/Engine/Materials/Meniscus.h OrraMetal/Game/Environment/Installed.h OrraMetal/Game/Environment/CrystalFinish.h OrraMetal/Game/Environment/Stock/Page.h OrraMetal/Game/Environment/SurfaceStream.metal OrraMetal/Engine/Streaming/StreamingFeedback.metal OrraMetal/Game/City/Paving.metal OrraMetal/Game/City/Joiner.h OrraMetal/Game/City/TideMark.h OrraMetal/Game/City/TideFilm.metal OrraMetal/Game/City/Quarry.metal OrraMetal/Game/Physics/StreetFilm.h OrraMetal/Game/Physics/WetPath.h OrraMetal/Game/Physics/StreetReach.h OrraMetal/Game/Lighting/Weather/Pond.h OrraMetal/Game/Lighting/Weather/Deposit.metal OrraMetal/Game/Lighting/Rays/WaterColumn.h OrraMetal/Game/Lighting/Rays/Media.h OrraMetal/Game/Lighting/Casement.h OrraMetal/Game/Lighting/Casement.metal OrraMetal/Engine/Render/Rays/SceneRay.metal OrraMetal/Engine/Render/Rays/FittedMesh.metal OrraMetal/Game/Lighting/Rays/StreetRays.metal OrraMetal/Game/Lighting/Rays/Radiance.metal OrraMetal/Game/Lighting/Emitter.metal OrraMetal/Game/Lighting/GrainReflection.metal OrraMetal/Lighting/LampPath.h OrraMetal/Game/Characters/Nell/Glass.metal OrraMetal/Lighting/Pupil.h OrraMetal/Game/Lighting/CapOptics.h OrraMetal/Lighting/FrontGlass.metal OrraMetal/Game/Lighting/SphereLens.h OrraMetal/Game/Lighting/DropImage.metal OrraMetal/Game/Lighting/ParticleLight.metal OrraMetal/Game/Lighting/FieldLight.metal OrraMetal/Game/Physics/ParticleFrame.h OrraMetal/Game/Physics/ParticleExposure.h OrraMetal/Game/Lighting/DropLens.h OrraMetal/Game/Physics/Particles.metal OrraMetal/Game/Physics/FieldFrame.h OrraMetal/Engine/Physics/Thermo/CloudSample.h OrraMetal/Game/Physics/FieldHash.h OrraMetal/Game/Physics/CarrierCloud.h OrraMetal/Game/Physics/Gust.h OrraMetal/Game/Physics/RainPath.h OrraMetal/Game/Physics/Field.metal OrraMetal/Engine/Render/Reflections/HiZBuild.metal OrraMetal/Engine/Render/Reflections/HiZGrid.h OrraMetal/Engine/Render/Visuals/HybridReflections.h OrraMetal/Engine/Render/Visuals/HybridReflections.metal OrraMetal/Game/Lighting/Rays/StreetReturn.metal
	sed '/^#pragma once/d' $^ > $(OUT)/Glass.metal
	xcrun -sdk macosx metal -fmodules-cache-path=$(OUT)/Cache -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror $(OUT)/Glass.metal -o $@

vpath %.cpp OrraMetal/Game/Characters/Nell OrraMetal/Game/City OrraMetal/Game/Enemies OrraMetal/Game/Runtime
$(OUT)/%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OUT)/Runtime.o: OrraMetal/Game/Runtime/Runtime.mm
	$(CXX) $(CXXFLAGS) -fobjc-arc -fmodules-cache-path=$(OUT)/Cache -c $< -o $@

$(OUT)/SaintOrra: $(OBJECTS)
	$(CXX) $^ -o $@ -lz -lcompression $(FRAMEWORKS)
-include $(OBJECTS:.o=.d)

TEST_NAMES := BenchTest CrossingTest TravelCameraTest WharfTest BerthTest BackwaterTest RunletTest SillTest GoodsTest TideMarkTest SoundingsTest WaterEdgeTest LineTest CutTest SpineTest BondTest HingeTest AirwayTest JoinerTest TakingInTest QuayRailTest CleftTest CollectorTest TributeTest EstateTest StreetIronTest RankTest ProspectTest SurfaceAtlasTest SurfaceLensTest SurfaceUploadTest RungContactTest HomeTest AlarmTest DoveStepTest PlumageTest PinionTest RatTest FlagsTest IrisTest RhizomeTest WrackTest WashTest GasServiceTest PressTest TreadBindingTest ExposureEndTest AfterglowTest OculusTest ViaductTest CarrierCloudTest FilterTest PassageTest OperatingTest WarehouseReturnTest FactorsTest HabitatTest PlaneTest SeasonTest RootworkTest ForecourtTest LighterTest WellTest HemTest TravelTest TravelLiftTest InterceptorTest CargoTest LitterTest CarrierViewTest RunoffFlightTest StockTest WeldMotionTest FractureWeldTest FilmGripTest ArcadeTest LoftTest BankTest CondensationTest LiftTest AirCargoTest BuildingReturn SurfaceProjectionTest RoofDripTest StreetFilmTest MarkerTest SettlementTest SurfaceServiceTest SurfaceFilmTest FineLandingTest PrecisionTest OpticalRainTest FrontGlassTest CasementLightTest LensFluxTest JetTest PorosityTest FieldTest PopulationTest SupportMotionTest FootingSurfaceTest ContactTraceTest FramingTest DefenseHandoffTest SupportReceiptTest CutReceiptTest BrocadeTest BrocadeEnergyTest VariationTest EntityTest PlayerScheduleTest CombatMotionTest CombatPrintTest YewTest TraversalTest EventsTest TileTest RiverTest ShelterTest DoveTest MoistureTest SurfaceTest DriveTest PhysicsTest ClimateTest MewsTest FanlightTest MarginsTest SwardTest OutletTest FittingsTest RainRoomTest RainTimbreTest FilterSoundTest WaterworksTest ProvisionTest VariationWorldTest DripTest StreetBedTest CasementTest BotanyTest CombatTest DirectedContactTest HandReceiverTest RigidTest FluidTest WaterStressTest WetBoundaryTest FractureTest ObstructionTest ClothSurfaceTest CombatPolicyTest CombatLinksTest CombatRigTest CombatDeliveryTest CombatAdmissionTest RecoilTest RayTreeTest ParticleTest FilamentTest LightingTest LightBindings LayerHistoryTest DisplayResponseTest BeamTest FixtureTest DropLensTest SphereLensTest DropTransportTest StormLightTest LightingUpdates RenderTilesTest PageSourceTest BakeTest BakeVisibility WeatherShelterTest VisibilityLightBins VisibilityGasAtlas VisibilityRanges VisibilitySkyline VisibilityOcclusion VisibilityCasters RootTest StrandTest MovieColorTest FerryTest KilnContactTest KilnTest WeatherTest ApplauseInjuryTest ImpactTest PillarContactTest GalleryContactTest CourtContactTest CourtTest AshTest VowTest PillarTest RookTest RookContactTest WeaveTest ParryTest BraceTest FaceTest InspectionTest ArmReachTest ApplauseTest EnsembleTest StrokeTest PlayerPoseTest ActorHistoryTest TapeTest LidsTest ExportStatsTest WindowTest ShotTest PalmTest DashTest CheckpointTest JumpForceTest JumpStairsTest JumpClothTest JumpTest DrapeTest GroomTest TempleTest HairMotionTest ControlsTest ClothTest SoundTest EngineTest FrameStatsTest RigTest PlantTest SupportDriveTest StairPoseTest CityTest CastTest ProcessionTest
TEST_NAMES += HydraulicTest BasinTransportTest
TEST_NAMES += SceneCameraTest LensPrescriptionTest CameraClearanceTest CameraTracksAndFollowTest CinemaLabAndControllerTest
TEST_NAMES += FaceSweepTest FlexureTest GloveBoundsTest ImpactAudioTest MaterialSeatTest PalmBoundsTest ResidentRestTest RestTest SeparatingAxisTest SurfaceSweepTest
TEST_NAMES += DirectedSurfaceTest FaceChartTest PairedContactTest ResponseFrameTest
TEST_NAMES += ChannelFluxTest
TEST_NAMES += SkyCity SkyOracle
TEST_NAMES += ArrivalOwnerTest ArrivalPalmTest ArrivalSurfaceTest AuthorityTest ContactPatchTest EnvironmentDriveTest EnvironmentReceiptTest EnvironmentalTest PresentedSidesTest RestResumeTest
TEST_NAMES += WaterColumnTest WaterIndexTest LiquidOpticsTest LiquidRouteTest
TEST_NAMES += CapOpticsTest DropShapeTest DropTiltTest GlassFlowTest
TEST_NAMES += CarrierSourceTest
TEST_NAMES += RestPartitionTest VitalityResourceTest
TEST_NAMES += RedemptionTest ResidentCampaignTest ResidentDigestTest ResidentReuseTest ResidentSleepTest ResidentWakeTest RoutingRevisionTest
TEST_NAMES += ArmEffortTest
TEST_NAMES += ContactContinuityTest ContactStampTest MarkExpiryTest ResidentMarkClockTest ResidentMarkSleepTest WriteRevisionTest
TEST_NAMES += ReceiverSeamTest
TEST_NAMES += CrouchTest RecoveryStepTest CervicalTest JointEnvelopeTest SideClearanceTest CarryFit
TEST_NAMES += WaterEquationTest LiquidPropertiesTest LiquidBindingTest WaveModesTest EnthalpyTest BasinExchangeTest
TEST_NAMES += LaminaTest ImmersionTest
TEST_NAMES += ScalpTest ArmResponseTest VisualIntentTest MovementTest VoluntaryTest TraversalGripTest TransferContactTest VisualResponseTest SupportStepTest MovementCoverageTest
TEST_NAMES += FloorCatchTest EvasionRouteTest DigitFitTest FootSupportTest ArmPassTest FreeHandTest
TEST_NAMES += StormPortTest HungIronTest ReliefTest
TEST_NAMES += BenchFloodTest DrainContinuityTest DrainageTest HydraulicResolutionTest RoofHeatTest StormService StreetDryTest StreetInventoryTest
TEST_NAMES += TerminalSitesTest QuietWatchTest
TEST_NAMES += ContactExchangeTest TravelWitness FabricResponseTest GuardTransferTest PanelAddressTest
TEST_NAMES += TensileLinkTest FabricConditionTest FabricContactTest WallPatchTest ArrestSurfaceTest
TEST_NAMES += ForcePathTest
TEST_NAMES += GuardWallTest
TEST_NAMES += UpperCurveTest
TEST_NAMES += PaviorTest
TEST_NAMES += RoadMaterialTest
TEST_NAMES += PavementSectionTest SurfaceLiquidTest LayerExchangeTest
TEST_NAMES += PavementFlowTest PoreSurfaceTest
TEST_NAMES += PavementBedTest
TEST_NAMES += PavementTileTest
TEST_NAMES += EntrainedAirTest
TEST_NAMES += SurfaceWorkTest
TEST_NAMES += PrintTest
$(OUT)/PrintTest: TEST_FRAMEWORKS := -lcompression
TEST_NAMES += PavingSlotTest PavementSedimentTest
TEST_NAMES += RainLandingTest PavementCatchmentTest CoreArchitectureTest EventTickSchedulerTest HtnAndGraphTest JoltPhysicsUpgradeTest CombatDestructionTest ConfigSystemTest AllCoreScalingTest RuntimeTier1Test ToolingGameplayTier3Test
TEST_NAMES += PavementStormTest
# Opt-in profiles. Keep machine-dependent timings out of the pass/fail tests.
$(OUT)/StreetWorkload: $(OUT)/tests-StreetWorkload.o $(OUT)/City.o
	$(CXX) $^ -o $@ -lz
-include $(OUT)/tests-StreetWorkload.d
$(OUT)/JoltHeadToHeadBench: $(OUT)/tests-JoltHeadToHeadBench.o
	$(CXX) $^ -o $@ -lz
-include $(OUT)/tests-JoltHeadToHeadBench.d

TEST_NAMES += PavementContactTest
TEST_NAMES += SkinRunTest OrnamentTest AppearanceTest
TEST_NAMES += RemoteProtocolTest
TEST_NAMES += RemoteInspectTest
TEST_NAMES += SimulationSpanTest CityProfileTest WitnessRuntimeTest AtomicOutputTest StartupServiceTest StudioProfilesTest RegistryLayersTest PresetLibraryTest
TEST_NAMES += MigratedControlsTest SubmissionCostTest MigratedSoundTest SpatialAudioResponseTest
TEST_BINS := $(addprefix $(OUT)/,$(TEST_NAMES))
ENCOUNTER_OBJECTS := $(addprefix $(OUT)/,City.o Cast.o Procession.o Players.o Mourners.o Deep.o)

$(OUT)/SkinRunTest: $(OUT)/Physics.o $(OUT)/Groom.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS)
$(OUT)/PanelAddressTest: $(OUT)/Nell.o $(OUT)/Groom.o $(OUT)/Lids.o
$(OUT)/TravelWitness $(OUT)/StormPortTest $(OUT)/HungIronTest $(OUT)/ReliefTest: $(OUT)/City.o
$(OUT)/BenchFloodTest $(OUT)/DrainContinuityTest $(OUT)/DrainageTest $(OUT)/HydraulicResolutionTest $(OUT)/RoofHeatTest $(OUT)/StormService $(OUT)/PavingSlotTest $(OUT)/PavementCatchmentTest $(OUT)/PavementContactTest $(OUT)/StreetDryTest $(OUT)/StreetInventoryTest: $(OUT)/City.o
$(OUT)/EnvironmentDriveTest: $(OUT)/Physics.o
$(OUT)/GuardWallTest: $(OUT)/Groom.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS)
$(OUT)/EnvironmentDriveTest $(OUT)/ArrivalSurfaceTest $(OUT)/RestResumeTest $(OUT)/CrouchTest $(OUT)/RecoveryStepTest $(OUT)/CarryFit: $(OUT)/Groom.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS)

$(OUT)/TreadBindingTest $(OUT)/PhysicsTest $(OUT)/DriveTest: $(OUT)/Physics.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS)

# The contact fixture requires authored tread points supplied by boot_contact.py.
$(OUT)/BootContact: $(OUT)/tests-BootContact.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/tests-DryCity.o
	$(CXX) $^ -o $@ -lz
-include $(OUT)/tests-BootContact.d
$(OUT)/tests-BrocadeTest.o: CXXFLAGS += -I$(OPTICS)
$(OUT)/tests-%.o: OrraMetal/tests/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OUT)/EvasionRouteTest $(OUT)/HairMotionTest $(OUT)/ClothTest $(OUT)/RigTest $(OUT)/PlantTest $(OUT)/SupportDriveTest: $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/tests-DryCity.o
$(OUT)/StrandTest $(OUT)/StairPoseTest $(OUT)/DashTest $(OUT)/CheckpointTest $(OUT)/JumpForceTest $(OUT)/JumpStairsTest $(OUT)/JumpClothTest $(OUT)/JumpTest: $(OUT)/Rig.o $(OUT)/Nell.o $(ENCOUNTER_OBJECTS)
$(OUT)/PlayerPoseTest $(OUT)/ApplauseTest: $(OUT)/Players.o
$(OUT)/TerminalSitesTest $(OUT)/ReceiverSeamTest: $(OUT)/Nell.o $(OUT)/Lids.o
$(OUT)/LidsTest: $(OUT)/Nell.o $(OUT)/Lids.o
$(OUT)/OrnamentTest: $(OUT)/Nell.o $(OUT)/Lids.o
$(OUT)/TraversalGripTest $(OUT)/TransferContactTest $(OUT)/MovementCoverageTest: $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(OUT)/Groom.o $(ENCOUNTER_OBJECTS)
$(OUT)/DefenseHandoffTest $(OUT)/SupportReceiptTest $(OUT)/CutReceiptTest $(OUT)/LiftTest $(OUT)/CombatRigTest $(OUT)/ArmEffortTest $(OUT)/CombatPrintTest $(OUT)/CombatDeliveryTest $(OUT)/ParryTest $(OUT)/BraceTest $(OUT)/FaceTest $(OUT)/InspectionTest $(OUT)/ArmReachTest: $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS)
$(OUT)/GroomTest $(OUT)/ParryTest: $(OUT)/Groom.o
$(OUT)/CityProfileTest $(OUT)/PageSourceTest $(OUT)/RenderTilesTest $(OUT)/SkyCity $(OUT)/BakeTest $(OUT)/BakeVisibility $(OUT)/WeatherShelterTest $(OUT)/VisibilityLightBins $(OUT)/VisibilityGasAtlas $(OUT)/VisibilityRanges $(OUT)/VisibilitySkyline $(OUT)/VisibilityOcclusion $(OUT)/YewTest $(OUT)/DoveTest $(OUT)/TileTest $(OUT)/ShelterTest $(OUT)/RiverTest $(OUT)/RungContactTest $(OUT)/CityTest $(OUT)/ClimateTest $(OUT)/MewsTest $(OUT)/FanlightTest $(OUT)/MarginsTest $(OUT)/SwardTest $(OUT)/OutletTest $(OUT)/FittingsTest $(OUT)/RainRoomTest $(OUT)/RainTimbreTest $(OUT)/WaterworksTest $(OUT)/ProvisionTest $(OUT)/VariationWorldTest $(OUT)/DripTest $(OUT)/StreetBedTest $(OUT)/CasementTest $(OUT)/BankTest $(OUT)/LoftTest $(OUT)/ArcadeTest $(OUT)/StockTest $(OUT)/LitterTest $(OUT)/CargoTest $(OUT)/InterceptorTest $(OUT)/HemTest $(OUT)/WellTest $(OUT)/LighterTest $(OUT)/ForecourtTest $(OUT)/PlaneTest $(OUT)/SeasonTest $(OUT)/RootworkTest $(OUT)/HabitatTest $(OUT)/FactorsTest $(OUT)/WarehouseReturnTest $(OUT)/ViaductTest $(OUT)/OculusTest $(OUT)/GasServiceTest $(OUT)/WrackTest $(OUT)/WashTest $(OUT)/FlagsTest $(OUT)/IrisTest $(OUT)/RhizomeTest $(OUT)/HomeTest $(OUT)/AlarmTest $(OUT)/DoveStepTest $(OUT)/PlumageTest $(OUT)/PinionTest $(OUT)/RatTest $(OUT)/ProspectTest $(OUT)/RankTest $(OUT)/StreetIronTest $(OUT)/EstateTest $(OUT)/TributeTest $(OUT)/CollectorTest $(OUT)/CleftTest $(OUT)/QuayRailTest $(OUT)/TakingInTest $(OUT)/JoinerTest $(OUT)/AirwayTest $(OUT)/HingeTest $(OUT)/BondTest $(OUT)/CutTest $(OUT)/LineTest $(OUT)/WaterEdgeTest $(OUT)/LiquidRouteTest $(OUT)/SoundingsTest $(OUT)/TideMarkTest $(OUT)/GoodsTest $(OUT)/SillTest $(OUT)/RunletTest $(OUT)/BackwaterTest $(OUT)/BerthTest $(OUT)/WharfTest $(OUT)/TravelCameraTest $(OUT)/CrossingTest $(OUT)/BenchTest $(OUT)/BuildingReturn $(OUT)/BotanyTest: $(OUT)/City.o
$(OUT)/WeatherTest: $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS)
$(OUT)/AshTest: $(ENCOUNTER_OBJECTS)
$(OUT)/PillarTest: $(ENCOUNTER_OBJECTS)
$(OUT)/EnsembleTest: $(OUT)/Deep.o $(OUT)/Mourners.o
$(OUT)/RookTest $(OUT)/StrokeTest $(OUT)/VisibilityCasters $(OUT)/CastTest $(OUT)/WitnessRuntimeTest $(OUT)/ProcessionTest: $(ENCOUNTER_OBJECTS)
$(OUT)/MovieColorTest: TEST_FRAMEWORKS := -framework Accelerate -framework CoreVideo -framework CoreFoundation
$(TEST_BINS): $(OUT)/%: $(OUT)/tests-%.o
	$(CXX) $^ -o $@ -lz $(TEST_FRAMEWORKS)
$(OUT)/tests-LayerOrderTest.o $(OUT)/tests-VolumeHistory.o $(OUT)/tests-CapOpticsGpu.o $(OUT)/tests-MediumBankGpu.o $(OUT)/tests-WaterColumnGpu.o $(OUT)/tests-SkyAccess.o $(OUT)/tests-PondTest.o $(OUT)/tests-WetStoneTest.o $(OUT)/tests-QuarryTest.o $(OUT)/tests-CoursingGpu.o $(OUT)/tests-StreetCourse.o $(OUT)/tests-StreetSurvey.o $(OUT)/tests-StreetParity.o $(OUT)/tests-GustTest.o $(OUT)/tests-RainPathTest.o $(OUT)/tests-TouchTest.o $(OUT)/tests-ChannelMapTest.o $(OUT)/tests-WoodGpu.o $(OUT)/tests-RayTraceTest.o $(OUT)/tests-LampPathTest.o $(OUT)/tests-RayAreaTest.o $(OUT)/tests-LightGraphTest.o $(OUT)/tests-SurfaceMetalTest.o $(OUT)/tests-GuideTest.o $(OUT)/tests-TreadSurfaceTest.o $(OUT)/tests-SpineSurfaceTest.o $(OUT)/tests-DressTest.o $(OUT)/tests-JewelleryTest.o $(OUT)/tests-GloveTest.o $(OUT)/tests-CollarTest.o $(OUT)/tests-BlinkTest.o $(OUT)/tests-FurrowTest.o $(OUT)/tests-BenchEdges.o $(OUT)/tests-TideGpu.o $(OUT)/tests-YokeTest.o $(OUT)/tests-TissueTest.o $(OUT)/tests-MaterialsFluidGasTest.o $(OUT)/tests-GpuVisibilityPlacementTest.o $(OUT)/tests-NubisTerrainGiTest.o $(OUT)/tests-CheckerboardAndRenderTest.o $(OUT)/tests-StreamingEngineTest.o $(OUT)/tests-MetalPipelinesTest.o $(OUT)/tests-ActorStructureTest.o $(OUT)/tests-RenderTier2Test.o $(OUT)/tests-CinemaCameraOpticsTest.o $(OUT)/tests-CinemaCameraFrontierTest.o $(OUT)/tests-FrontierVisuals2030Test.o: $(OUT)/tests-%.o: OrraMetal/tests/%.mm
	$(CXX) $(CXXFLAGS) -fobjc-arc -fmodules-cache-path=$(OUT)/Cache -c $< -o $@
$(OUT)/QuarryTest: $(OUT)/tests-QuarryTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal -lz
$(OUT)/LayerOrderTest $(OUT)/VolumeHistory $(OUT)/PondTest $(OUT)/WetStoneTest $(OUT)/CoursingGpu $(OUT)/StreetCourse $(OUT)/CapOpticsGpu $(OUT)/MediumBankGpu $(OUT)/WaterColumnGpu $(OUT)/SkyAccess $(OUT)/StreetSurvey $(OUT)/StreetParity: $(OUT)/%: $(OUT)/tests-%.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/ChannelMapTest $(OUT)/WoodGpu: $(OUT)/%: $(OUT)/tests-%.o
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal -framework MetalKit
$(OUT)/RayTraceTest: $(OUT)/tests-RayTraceTest.o $(OUT)/City.o
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/GustTest: $(OUT)/tests-GustTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/RainPathTest: $(OUT)/tests-RainPathTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/SurfaceMetalTest: $(OUT)/tests-SurfaceMetalTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/LightGraphTest: $(OUT)/tests-LightGraphTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/ActorStructureTest: $(OUT)/tests-ActorStructureTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/LampPathTest: $(OUT)/tests-LampPathTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/RayAreaTest: $(OUT)/tests-RayAreaTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/BakeDistricts: $(OUT)/tests-BakeDistricts.o $(OUT)/City.o
	$(CXX) $^ -o $@ -lz
-include $(OUT)/tests-GustTest.d $(OUT)/tests-PondTest.d $(OUT)/tests-WetStoneTest.d $(OUT)/tests-CapOpticsGpu.d $(OUT)/tests-MediumBankGpu.d $(OUT)/tests-WaterColumnGpu.d $(OUT)/tests-SkyAccess.d $(OUT)/tests-LayerOrderTest.d $(OUT)/tests-VolumeHistory.d $(OUT)/tests-StreetCourse.d $(OUT)/tests-StreetSurvey.d $(OUT)/tests-StreetParity.d $(OUT)/tests-RainPathTest.d $(OUT)/tests-ChannelMapTest.d $(OUT)/tests-WoodGpu.d $(OUT)/tests-RayTraceTest.d $(OUT)/tests-LampPathTest.d $(OUT)/tests-ActorStructureTest.d $(OUT)/tests-RayAreaTest.d $(OUT)/tests-LightGraphTest.d $(OUT)/tests-SurfaceMetalTest.d $(OUT)/tests-BakeDistricts.d
$(OUT)/MaterialsFluidGasTest $(OUT)/GpuVisibilityPlacementTest $(OUT)/NubisTerrainGiTest $(OUT)/CheckerboardAndRenderTest $(OUT)/RenderTier2Test $(OUT)/CinemaCameraOpticsTest $(OUT)/CinemaCameraFrontierTest $(OUT)/FrontierVisuals2030Test: $(OUT)/%: $(OUT)/tests-%.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/StreamingEngineTest: $(OUT)/tests-StreamingEngineTest.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal -lcompression
-include $(OUT)/tests-MaterialsFluidGasTest.d $(OUT)/tests-GpuVisibilityPlacementTest.d $(OUT)/tests-NubisTerrainGiTest.d $(OUT)/tests-CheckerboardAndRenderTest.d $(OUT)/tests-RenderTier2Test.d $(OUT)/tests-CinemaCameraOpticsTest.d $(OUT)/tests-CinemaCameraFrontierTest.d $(OUT)/tests-FrontierVisuals2030Test.d $(OUT)/tests-StreamingEngineTest.d
$(OUT)/BenchEdges: $(OUT)/tests-BenchEdges.o
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
-include $(OUT)/tests-BenchEdges.d
$(OUT)/MetalPipelinesTest: $(OUT)/tests-MetalPipelinesTest.o | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
-include $(OUT)/tests-MetalPipelinesTest.d
$(OUT)/TideGpu: $(OUT)/tests-TideGpu.o | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -framework Foundation -framework Metal
$(OUT)/YokeTest: $(OUT)/tests-YokeTest.o $(OUT)/Nell.o | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/TissueTest: $(OUT)/tests-TissueTest.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/TreadSurfaceTest: $(OUT)/tests-TreadSurfaceTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/SpineSurfaceTest: $(OUT)/tests-SpineSurfaceTest.o $(OUT)/Groom.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal -framework Accelerate
$(OUT)/DressTest: $(OUT)/tests-DressTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/JewelleryTest: $(OUT)/tests-JewelleryTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/GloveTest: $(OUT)/tests-GloveTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/CollarTest: $(OUT)/tests-CollarTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/TouchTest: $(OUT)/tests-TouchTest.o $(OUT)/Groom.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/GuideTest: $(OUT)/tests-GuideTest.o $(OUT)/Groom.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/BlinkTest: $(OUT)/tests-BlinkTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
$(OUT)/FurrowTest: $(OUT)/tests-FurrowTest.o $(OUT)/Rig.o $(OUT)/Nell.o $(OUT)/Lids.o $(ENCOUNTER_OBJECTS) | $(OUT)/Glass.metallib
	$(CXX) $^ -o $@ -lz -framework Foundation -framework Metal
-include $(OUT)/tests-TouchTest.d $(OUT)/tests-GuideTest.d $(OUT)/tests-DressTest.d $(OUT)/tests-SpineSurfaceTest.d $(OUT)/tests-TreadSurfaceTest.d $(OUT)/tests-JewelleryTest.d $(OUT)/tests-GloveTest.d $(OUT)/tests-CollarTest.d $(OUT)/tests-BlinkTest.d $(OUT)/tests-FurrowTest.d $(OUT)/tests-TideGpu.d $(OUT)/tests-YokeTest.d $(OUT)/tests-TissueTest.d

# A diagnostic executable with a test-only allocation counter.
$(OUT)/TickCost: $(OUT)/tests-TickCost.o $(OUT)/Rig.o $(OUT)/Nell.o $(ENCOUNTER_OBJECTS)
	$(CXX) $^ -o $@ -lz
-include $(OUT)/tests-DryCity.d $(OUT)/tests-TickCost.d
-include $(addprefix $(OUT)/tests-,$(addsuffix .d,$(TEST_NAMES)))

.PHONY: style check analyze
style:
	xcrun clang-format --dry-run --Werror $(shell find OrraMetal/Engine OrraMetal/Game OrraMetal/tests -type f \( -name '*.hpp' -o -name '*.h' -o -name '*.cpp' -o -name '*.mm' -o -name '*.inl' \) ! -path '*/Generated/*' ! -path '*/Docs/*' | sort)

# Analyze one translation unit at a time. Exclude generated look functions.
analyze:
	set -e; for unit in $(wildcard OrraMetal/Game/Characters/Nell/*.cpp OrraMetal/Game/City/*.cpp OrraMetal/Game/Enemies/*.cpp OrraMetal/Game/Runtime/*.cpp); do \
	  $(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) --analyze -Xanalyzer -analyzer-output=text "$$unit"; done
	$(CXX) $(filter-out -MMD -MP,$(CXXFLAGS)) -fobjc-arc -fmodules-cache-path=$(OUT)/Cache --analyze -Xanalyzer -analyzer-output=text OrraMetal/Game/Runtime/Runtime.mm

-include $(OUT)/tests-CoursingGpu.d
check: style all $(OUT)/BootContact $(OUT)/MetalPipelinesTest $(OUT)/ActorStructureTest $(OUT)/TideGpu $(OUT)/BenchEdges $(OUT)/LayerOrderTest $(OUT)/VolumeHistory $(OUT)/QuarryTest $(OUT)/PondTest $(OUT)/WetStoneTest $(OUT)/CoursingGpu $(OUT)/StreetCourse $(OUT)/StreetSurvey $(OUT)/StreetParity $(OUT)/SkyAccess $(OUT)/CapOpticsGpu $(OUT)/MediumBankGpu $(OUT)/WaterColumnGpu $(OUT)/ChannelMapTest $(OUT)/WoodGpu $(OUT)/RayTraceTest $(OUT)/LampPathTest $(OUT)/RayAreaTest $(OUT)/LightGraphTest $(OUT)/SurfaceMetalTest $(OUT)/GustTest $(OUT)/RainPathTest $(OUT)/BakeDistricts $(OUT)/MaterialsFluidGasTest $(OUT)/GpuVisibilityPlacementTest $(OUT)/NubisTerrainGiTest $(OUT)/CheckerboardAndRenderTest $(OUT)/StreamingEngineTest $(OUT)/RenderTier2Test $(OUT)/CinemaCameraOpticsTest $(OUT)/CinemaCameraFrontierTest $(OUT)/FrontierVisuals2030Test $(TEST_BINS) $(OUT)/YokeTest $(OUT)/TissueTest $(OUT)/GuideTest $(OUT)/BlinkTest $(OUT)/FurrowTest $(OUT)/CollarTest $(OUT)/GloveTest $(OUT)/JewelleryTest $(OUT)/DressTest $(OUT)/SpineSurfaceTest $(OUT)/TreadSurfaceTest
	$(OUT)/MaterialsFluidGasTest
	$(OUT)/GpuVisibilityPlacementTest
	$(OUT)/NubisTerrainGiTest
	$(OUT)/CheckerboardAndRenderTest
	$(OUT)/StreamingEngineTest
	$(OUT)/RenderTier2Test
	$(OUT)/CinemaCameraOpticsTest
	$(OUT)/CinemaCameraFrontierTest
	$(OUT)/FrontierVisuals2030Test
	$(OUT)/LayerOrderTest
	$(OUT)/VolumeHistory
	$(OUT)/PondTest
	$(OUT)/WetStoneTest
	$(OUT)/QuarryTest
	$(OUT)/CoursingGpu
	$(OUT)/StreetCourse
	$(OUT)/StreetSurvey
	$(OUT)/StreetParity
	$(OUT)/SkyAccess
	$(OUT)/WaterColumnGpu
	$(OUT)/MediumBankGpu
	$(OUT)/CapOpticsGpu
	$(OUT)/ChannelMapTest
	$(OUT)/WoodGpu
	$(OUT)/MetalPipelinesTest
	$(OUT)/RayTraceTest
	$(OUT)/LampPathTest
	$(OUT)/ActorStructureTest
	$(OUT)/RayAreaTest
	$(OUT)/LightGraphTest
	$(OUT)/SurfaceMetalTest
	$(OUT)/GustTest
	$(OUT)/RainPathTest
	$(OUT)/GuideTest
	$(OUT)/BlinkTest
	$(OUT)/FurrowTest
	$(OUT)/CollarTest
	$(OUT)/YokeTest
	$(OUT)/TideGpu
	$(OUT)/BenchEdges
	$(OUT)/GloveTest
	$(OUT)/JewelleryTest
	$(OUT)/DressTest
	$(OUT)/SpineSurfaceTest
	$(OUT)/TreadSurfaceTest
	$(OUT)/TissueTest
	set -e; for test in $(filter-out $(OUT)/StairPoseTest,$(TEST_BINS)); do "$$test"; done
	$(OUT)/StairPoseTest --strict
	$(OUT)/StairPoseTest --strict --reverse
	set -e; for dir in "" "--reverse"; do \
	  $(OUT)/StairPoseTest --strict $$dir --pause 240; \
	  $(OUT)/StairPoseTest --strict $$dir --turn; \
	  $(OUT)/StairPoseTest --strict $$dir --half; \
	done
	python3 -B OrraMetal/tests/ProvenanceTest.py
	python3 -B OrraMetal/tests/GraphTest.py
	python3 -B OrraMetal/tests/RouteProofTest.py
	python3 -B OrraMetal/tests/PlaybackTraceTest.py
	python3 -B OrraMetal/tests/BuildClaim.py
	python3 OrraMetal/tests/Arguments.py
	python3 -B OrraMetal/tests/boot_contact.py --built
