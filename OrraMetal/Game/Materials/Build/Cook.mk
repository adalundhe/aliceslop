# Run from the game root alongside the native game Makefile.
# The executable registers the same nodes that supply the game package.
$(OUT)/OrraFoundry: OrraMetal/Game/Materials/Build/Cook.mm OrraMetal/Game/Materials/Build/Cook.mk OrraMetal/Makefile
	@mkdir -p $(OUT)/Cache
	$(CXX) $(CXXFLAGS) -fobjc-arc -fmodules-cache-path=$(OUT)/Cache -IOrraMetal/Engine -IOrraMetal/Game/Materials/Delivery -IOrraMetal/Game/Materials/Contact -ffp-contract=off -MMD -MF $(OUT)/OrraFoundry.d $< -o $@ -lz -lcompression -framework Foundation -framework Accelerate -framework Metal -framework QuartzCore
-include $(OUT)/OrraFoundry.d

.PHONY: foundry foundry-check
FOUNDRY_OUT ?= Saved/OrraMetal/Materials
foundry: $(OUT)/OrraFoundry
	$(OUT)/OrraFoundry "$(FOUNDRY_OUT)" foundry:verified

$(OUT)/StockChartTest $(OUT)/WetStockTest: $(OUT)/%: OrraMetal/tests/%.cpp
	@mkdir -p $(OUT)
	$(CXX) $(CXXFLAGS) -ffp-contract=off -MMD -MF $@.d $< -o $@ -lcompression -lz
-include $(OUT)/StockChartTest.d $(OUT)/WetStockTest.d

foundry-check: $(OUT)/OrraFoundry $(OUT)/PrintTest $(OUT)/StockChartTest $(OUT)/WetStockTest
	$(OUT)/OrraFoundry "$(FOUNDRY_OUT)" foundry:collection
	$(OUT)/PrintTest
	$(OUT)/StockChartTest "$(FOUNDRY_OUT)/Foundry/Collection.stk"
	$(OUT)/WetStockTest
