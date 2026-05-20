BUILD := build

.PHONY: all build dirs clean clean-outputs clean-all run-mcnc run-3d plots help

# ── Default target ─────────────────────────────────────────────────────────────
all: build

# ── Build ──────────────────────────────────────────────────────────────────────
build:
	cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(BUILD) --parallel

# ── Directory creation ─────────────────────────────────────────────────────────
dirs:
	@mkdir -p output_pa2/plots output_3d/plots
	@echo "Output directories ready."

# ── Clean targets ──────────────────────────────────────────────────────────────

# Remove compiled objects but keep the executable (CMake built-in).
clean:
	cmake --build $(BUILD) --target clean 2>/dev/null || true

# Remove generated .out / .csv / .png results; recreate empty plot dirs.
clean-outputs:
	cmake --build $(BUILD) --targetz clean-outputs

# Remove the entire build directory (full rebuild needed after this).
clean-all:
	rm -rf $(BUILD)
	@echo "Build directory removed. Run 'make' to rebuild."

# ── Run experiments ────────────────────────────────────────────────────────────
run-mcnc: build dirs
	./$(BUILD)/floorplanner input_pa2 output_pa2

run-3d: build dirs
	./$(BUILD)/floorplanner input_3d output_3d

# ── Plotting ───────────────────────────────────────────────────────────────────
plots:
	python3 plot.py output_pa2 output_3d

# ── Help ───────────────────────────────────────────────────────────────────────
help:
	@echo ""
	@echo "Usage: make [target]"
	@echo ""
	@echo "  make              build the floorplanner executable"
	@echo "  make dirs         create output_pa2/plots and output_3d/plots"
	@echo "  make clean        remove compiled objects (keeps executable)"
	@echo "  make clean-outputs  remove .out / .csv / .png results, keep binary"
	@echo "  make clean-all    remove entire build/ directory"
	@echo "  make run-mcnc     run on MCNC benchmarks  (input_pa2 → output_pa2)"
	@echo "  make run-3d       run on 3D benchmarks    (input_3d  → output_3d)"
	@echo "  make plots        generate all floorplan plots from existing results"
	@echo "  make help         show this message"
	@echo ""
