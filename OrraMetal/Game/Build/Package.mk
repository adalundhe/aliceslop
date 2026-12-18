# Extend the game's Makefile without altering the executable's compilation recipe.
$(OUT)/SaintOrraPack.o: OrraMetal/Game/Build/Package.mm OrraMetal/Game/Build/Package.mk OrraMetal/Makefile
	@mkdir -p $(OUT)/Cache
	$(CXX) $(CXXFLAGS) -fobjc-arc -fmodules-cache-path=$(OUT)/Cache -c $< -o $@
$(OUT)/SaintOrraPack: $(OUT)/SaintOrraPack.o
	$(CXX) $^ -o $@ -lz -lcompression -framework Foundation -framework Metal -framework Accelerate
-include $(OUT)/SaintOrraPack.d
