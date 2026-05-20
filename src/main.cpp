#include <chrono>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>

#include "core/Problem.hpp"
#include "core/Placement.hpp"
#include "representation/SequencePair.hpp"
#include "representation/SequenceTriple.hpp"
#include "algorithm/SimulatedAnnealing.hpp"
#include "evaluation/Evaluator.hpp"
#include "constraint/OutlineConstraint.hpp"
#include "constraint/WirelengthConstraint.hpp"
#include "constraint/TSVConstraint.hpp"
#include "constraint/ThermalConstraint.hpp"
#include "constraint/HardTSVConstraint.hpp"
#include "constraint/CriticalWirelengthConstraint.hpp"
#include "constraint/PowerAwareThermalConstraint.hpp"
#include "io/Parser.hpp"

namespace fs  = std::filesystem;
using Clock   = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;

// TSV weights used when run_tsv_sweep = 1.
static const std::vector<double> TSV_SWEEP_WEIGHTS = {0.0, 1.0, 10.0};

// Hard TSV bounds used when run_constraint_sweep = 1 and use_hard_tsv = 1.
// Inspired by Lu et al. (2013): sweep over N0 values to study TSV-quality trade-off.
static const std::vector<long long> CONSTRAINT_SWEEP_TSV_BOUNDS = {50, 100, 200};

// ── Config ────────────────────────────────────────────────────────────────────

struct Config {
    double    lambdaOutline      = 1.0;
    double    lambdaWirelength   = 0.1;
    double    lambdaTSV          = 10.0;
    double    lambdaThermal      = 0.5;
    int       numLayers          = 0;       // 0 = auto-compute from module area + outline
    bool      hardOutline        = true;
    double    targetUtilization  = 0.85;
    bool      runTsvSweep        = false;   // sweep over TSV_SWEEP_WEIGHTS
    // Hard constraint options (Lu et al. abstraction)
    bool      useHardTSV         = false;   // enable HardTSVConstraint
    long long maxTSV             = 999999;  // N0: TSV_count <= maxTSV
    bool      useCriticalWL      = false;   // enable CriticalWirelengthConstraint
    double    maxCriticalWL      = 1e18;    // L0: critical_wirelength <= maxCriticalWL
    bool      runConstraintSweep = false;   // sweep max_tsv over CONSTRAINT_SWEEP_TSV_BOUNDS
    // Thermal mode
    bool      usePowerThermal   = false;   // false = area proxy, true = net-degree proxy
};

static Config loadConfig(const std::string& path) {
    Config cfg;
    std::ifstream f(path);
    if (!f) return cfg;

    std::string line;
    while (std::getline(f, line)) {
        auto hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        auto trim = [](std::string& s) {
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
            while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))  s.pop_back();
        };
        trim(key); trim(val);
        if (key.empty() || val.empty()) continue;

        try {
            if      (key == "num_layers")            cfg.numLayers          = std::stoi(val);
            else if (key == "hard_outline")           cfg.hardOutline        = (std::stoi(val) != 0);
            else if (key == "run_tsv_sweep")          cfg.runTsvSweep        = (std::stoi(val) != 0);
            else if (key == "use_hard_tsv")           cfg.useHardTSV         = (std::stoi(val) != 0);
            else if (key == "max_tsv")                cfg.maxTSV             = std::stoll(val);
            else if (key == "use_critical_wirelength")cfg.useCriticalWL      = (std::stoi(val) != 0);
            else if (key == "run_constraint_sweep")   cfg.runConstraintSweep = (std::stoi(val) != 0);
            else if (key == "use_power_thermal")      cfg.usePowerThermal    = (std::stoi(val) != 0);
            else {
                double v = std::stod(val);
                if      (key == "lambda_outline")          cfg.lambdaOutline    = v;
                else if (key == "lambda_wirelength")       cfg.lambdaWirelength = v;
                else if (key == "lambda_tsv")              cfg.lambdaTSV        = v;
                else if (key == "lambda_thermal")          cfg.lambdaThermal    = v;
                else if (key == "target_utilization")      cfg.targetUtilization= v;
                else if (key == "max_critical_wirelength") cfg.maxCriticalWL    = v;
                else    std::cerr << "config: unknown key '" << key << "' — ignored\n";
            }
        } catch (...) {
            std::cerr << "config: could not parse value for '" << key << "' — ignored\n";
        }
    }
    return cfg;
}

// ── Result record ─────────────────────────────────────────────────────────────

struct RunResult {
    std::string benchmark;
    std::string benchmarkGroup;   // "MCNC" or "3D"
    std::string representation;   // "SP" or "ST"
    std::string optimizer;        // "SA"
    int         layers;
    int         modules;
    int         nets;
    int         bboxWidth;
    int         bboxHeight;
    long long   area;
    double      cost;
    double      wirelength;
    long long   tsvCount;
    double      tsvWeight;
    bool        outlineSatisfied;
    double      runtimeSeconds;
    std::string outputFile;
    // Thermal metric (raw, unweighted)
    double      thermalRaw;       // area-proxy or power-proxy depending on mode
    bool        powerThermalMode; // which thermal was active
    // Hard-constraint fields (Lu et al. abstraction)
    bool        hardTsvEnabled;
    long long   maxTsv;           // -1 when disabled
    bool        critWLEnabled;
    double      maxCritWL;        // -1 when disabled
    double      criticalWirelength; // max per-net HPWL of best placement
    bool        hardFeasible;     // outline + all hard constraints satisfied
};

// ── Benchmark group / layer detection ─────────────────────────────────────────

static std::string detectGroup(const std::string& stem) {
    // 3D synthetic benchmarks always contain a layer-count suffix.
    if (stem.find("_2L") != std::string::npos ||
        stem.find("_3L") != std::string::npos ||
        stem.find("_4L") != std::string::npos)
        return "3D";
    return "MCNC";
}

// Returns the layer count encoded in the benchmark name, or 0 if none.
static int detectLayersFromName(const std::string& stem) {
    if (stem.find("_2L") != std::string::npos) return 2;
    if (stem.find("_3L") != std::string::npos) return 3;
    if (stem.find("_4L") != std::string::npos) return 4;
    return 0;
}

// ── Per-benchmark .out writer ─────────────────────────────────────────────────

static void writeResult(const std::string& path,
                        const Problem&     problem,
                        const Placement&   placement,
                        double             cost,
                        double             tsvWeight,
                        const std::string& repName)
{
    std::ofstream out(path);
    if (!out) throw std::runtime_error("Cannot open output file: " + path);

    int numLayers = problem.numLayers;
    std::vector<int> lMaxX(numLayers, 0), lMaxY(numLayers, 0);
    std::vector<int> lModules(numLayers, 0);
    long long tsvCount = 0;

    for (const auto& mp : placement.modules) {
        int z = mp.z;
        lMaxX[z]    = std::max(lMaxX[z], mp.x + mp.width);
        lMaxY[z]    = std::max(lMaxY[z], mp.y + mp.height);
        lModules[z]++;
    }

    for (const auto& net : problem.nets) {
        std::vector<bool> seen(numLayers, false);
        for (int id : net.moduleIds)
            seen[placement.modules[id].z] = true;
        int distinct = 0;
        for (bool b : seen) if (b) ++distinct;
        if (distinct > 1) tsvCount += (distinct - 1);
    }

    out << "Representation "   << repName              << "\n";
    out << "NumLayers "        << numLayers            << "\n";
    out << "TSVWeight "        << tsvWeight            << "\n";
    out << "FootprintWidth "   << placement.bboxWidth  << "\n";
    out << "FootprintHeight "  << placement.bboxHeight << "\n";
    out << "FootprintArea "    << placement.bboxArea   << "\n";
    out << "TSVCount "         << tsvCount             << "\n";
    out << "Cost "             << cost                 << "\n";

    for (int z = 0; z < numLayers; ++z) {
        long long lArea = static_cast<long long>(lMaxX[z]) * lMaxY[z];
        out << "Layer " << z
            << " bbox=" << lMaxX[z] << "x" << lMaxY[z]
            << " area=" << lArea
            << " modules=" << lModules[z] << "\n";
    }

    out << "Modules\n";
    for (const auto& mp : placement.modules) {
        const auto& mod = problem.modules[mp.moduleId];
        out << "Module " << mp.moduleId
            << " name="  << mod.name
            << " x="     << mp.x
            << " y="     << mp.y
            << " z="     << mp.z
            << " w="     << mp.width
            << " h="     << mp.height << "\n";
    }
}

// ── CSV summary writer ────────────────────────────────────────────────────────

static void writeSummaryCSV(const std::string&            path,
                             const std::vector<RunResult>& results)
{
    std::ofstream csv(path);
    if (!csv) throw std::runtime_error("Cannot open CSV file: " + path);

    csv << "benchmark,benchmark_group,representation,optimizer,"
           "layers,modules,nets,"
           "bbox_width,bbox_height,area,"
           "cost,wirelength,tsv_count,tsv_weight,"
           "thermal_raw,thermal_mode,"
           "outline_satisfied,runtime_seconds,output_file,"
           "hard_tsv_enabled,max_tsv,critical_wl_enabled,max_critical_wl,"
           "critical_wirelength,feasible\n";

    for (const auto& r : results) {
        csv << r.benchmark        << ","
            << r.benchmarkGroup   << ","
            << r.representation   << ","
            << r.optimizer        << ","
            << r.layers           << ","
            << r.modules          << ","
            << r.nets             << ","
            << r.bboxWidth        << ","
            << r.bboxHeight       << ","
            << r.area             << ","
            << r.cost             << ","
            << r.wirelength       << ","
            << r.tsvCount         << ","
            << r.tsvWeight        << ","
            << r.thermalRaw       << ","
            << (r.powerThermalMode ? "power" : "area") << ","
            << (r.outlineSatisfied ? "yes" : "no") << ","
            << r.runtimeSeconds   << ","
            << r.outputFile       << ","
            << (r.hardTsvEnabled ? "yes" : "no") << ","
            << r.maxTsv           << ","
            << (r.critWLEnabled ? "yes" : "no") << ","
            << r.maxCritWL        << ","
            << r.criticalWirelength << ","
            << (r.hardFeasible ? "yes" : "no") << "\n";
    }
}

// ── Temperature calibration ───────────────────────────────────────────────────

static double calibrateStartTemp(const Problem&        problem,
                                 const Representation& initial,
                                 const Evaluator&      evaluator,
                                 std::mt19937&         rng,
                                 int                   samples      = 200,
                                 double                targetAccept = 0.80)
{
    auto   tmp  = initial.clone();
    double cost = evaluator.evaluate(problem, tmp->decode(problem));
    double sum  = 0.0;

    for (int k = 0; k < samples; ++k) {
        auto cand     = tmp->clone();
        cand->applyRandomMove(rng);
        double candCost = evaluator.evaluate(problem, cand->decode(problem));
        sum  += std::abs(candCost - cost);
        tmp   = std::move(cand);
        cost  = candCost;
    }

    double avgDelta = sum / samples;
    if (avgDelta < 1.0) return 1000.0;
    return -avgDelta / std::log(targetAccept);
}

// ── Per-benchmark runner ──────────────────────────────────────────────────────

static std::vector<RunResult> runBenchmark(const Problem&     problem,
                                           const std::string& stem,
                                           const std::string& benchmarkGroup,
                                           const std::string& outputDir,
                                           const Config&      cfg)
{
    int n = static_cast<int>(problem.modules.size());

    const double coolingRate  = 0.99;
    const double endTemp      = 0.01;
    const int    movesPerTemp = std::max(200, n * n);
    const unsigned seed       = 42;

    // Which TSV weights to try.
    std::vector<double> tsvWeights = cfg.runTsvSweep
        ? TSV_SWEEP_WEIGHTS
        : std::vector<double>{cfg.lambdaTSV};

    struct Run {
        std::string                     name;
        std::unique_ptr<Representation> initial;
        unsigned                        runSeed;
    };

    // Hard TSV bound schedule:
    // - constraint sweep: try CONSTRAINT_SWEEP_TSV_BOUNDS, then the configured max_tsv
    // - no sweep: just the configured max_tsv (or -1 if disabled)
    std::vector<long long> maxTsvBounds;
    if (cfg.useHardTSV) {
        if (cfg.runConstraintSweep) {
            for (long long b : CONSTRAINT_SWEEP_TSV_BOUNDS)
                maxTsvBounds.push_back(b);
            // Include the configured bound if it isn't already in the list.
            bool alreadyIn = false;
            for (long long b : CONSTRAINT_SWEEP_TSV_BOUNDS) if (b == cfg.maxTSV) { alreadyIn = true; break; }
            if (!alreadyIn) maxTsvBounds.push_back(cfg.maxTSV);
        } else {
            maxTsvBounds.push_back(cfg.maxTSV);
        }
    } else {
        maxTsvBounds.push_back(-1LL);   // -1 = disabled
    }

    // Precompute module power weights (net-degree) once per benchmark.
    // power[id] = number of nets module id participates in.
    std::vector<double> modulePower(problem.modules.size(), 0.0);
    if (cfg.usePowerThermal) {
        for (const auto& net : problem.nets)
            for (int id : net.moduleIds)
                modulePower[id] += 1.0;
    }

    std::vector<RunResult> results;

    for (double tsvW : tsvWeights) {
        for (long long maxTsvB : maxTsvBounds) {
            bool hardTsvOn = (maxTsvB >= 0);
            bool critWLOn  = cfg.useCriticalWL;

            Evaluator evaluator;
            evaluator.addConstraint(std::make_shared<OutlineConstraint>(),    cfg.lambdaOutline);
            evaluator.addConstraint(std::make_shared<WirelengthConstraint>(), cfg.lambdaWirelength);
            evaluator.addConstraint(std::make_shared<TSVConstraint>(),        tsvW);
            if (cfg.usePowerThermal)
                evaluator.addConstraint(
                    std::make_shared<PowerAwareThermalConstraint>(modulePower), cfg.lambdaThermal);
            else
                evaluator.addConstraint(std::make_shared<ThermalConstraint>(), cfg.lambdaThermal);
            // Hard constraints contribute zero to the cost; enforced via SA feasibility check.
            if (hardTsvOn)
                evaluator.addConstraint(std::make_shared<HardTSVConstraint>(maxTsvB), 0.0);
            if (critWLOn)
                evaluator.addConstraint(
                    std::make_shared<CriticalWirelengthConstraint>(cfg.maxCriticalWL), 0.0);

            std::vector<Run> runs;
            {
                std::mt19937 rngSP(seed);
                auto sp = std::make_unique<SequencePair>();
                sp->initializeRandom(problem, rngSP);
                runs.push_back({"SP", std::move(sp), seed});
            }
            {
                std::mt19937 rngST(seed + 1000);
                auto st = std::make_unique<SequenceTriple>();
                st->initializeRandom(problem, rngST);
                runs.push_back({"ST", std::move(st), seed + 1000});
            }

            if (cfg.runTsvSweep)
                std::cout << "  [TSV sweep] lambda_tsv=" << tsvW << "\n";
            if (hardTsvOn && cfg.runConstraintSweep)
                std::cout << "  [Constraint sweep] max_tsv=" << maxTsvB << "\n";

            for (auto& run : runs) {
                std::cout << "  [" << run.name << "] calibrating start temperature...\n";

                std::mt19937 calRng(run.runSeed + 1);
                double startTemp = calibrateStartTemp(problem, *run.initial, evaluator, calRng);

                std::cout << "  [" << run.name << "] T0=" << startTemp
                          << "  movesPerTemp=" << movesPerTemp << "\n";

                SimulatedAnnealing sa(startTemp, endTemp, coolingRate,
                                      movesPerTemp, run.runSeed, cfg.hardOutline);

                auto t0        = Clock::now();
                auto best      = sa.optimize(problem, *run.initial, evaluator);
                double elapsed = Seconds(Clock::now() - t0).count();

                Placement bestPl   = best->decode(problem);
                double    bestCost = evaluator.evaluate(problem, bestPl);

                bool outlineSat = (bestPl.bboxWidth  <= problem.outlineWidth) &&
                                  (bestPl.bboxHeight <= problem.outlineHeight);

                // Raw (unweighted) metrics for CSV reporting.
                double    wirelength = WirelengthConstraint().computePenalty(problem, bestPl);
                long long tsvCount   = HardTSVConstraint::computeTSVCount(problem, bestPl);
                double    critWL     = CriticalWirelengthConstraint::computeCriticalWL(problem, bestPl);
                double    thermalRaw = cfg.usePowerThermal
                    ? PowerAwareThermalConstraint::computeRaw(modulePower, bestPl)
                    : ThermalConstraint::computeRaw(problem, bestPl);

                bool tsvSat    = !hardTsvOn || (tsvCount <= maxTsvB);
                bool critWLSat = !critWLOn  || (critWL   <= cfg.maxCriticalWL);
                bool hardFeasible = outlineSat && tsvSat && critWLSat;

                std::cout << "  [" << run.name << "] bbox="
                          << bestPl.bboxWidth << "x" << bestPl.bboxHeight
                          << "  area=" << bestPl.bboxArea
                          << "  wl=" << static_cast<long long>(wirelength)
                          << "  tsvs=" << tsvCount
                          << "  thermal=" << static_cast<long long>(thermalRaw)
                          << (cfg.usePowerThermal ? "(pwr)" : "(area)");
                if (hardTsvOn)
                    std::cout << "  [max_tsv=" << maxTsvB << "]";
                std::cout << "  critWL=" << static_cast<long long>(critWL);
                if (critWLOn)
                    std::cout << " [max=" << static_cast<long long>(cfg.maxCriticalWL) << "]";
                std::cout << "  cost=" << bestCost
                          << "  outline=" << (outlineSat ? "YES" : "NO")
                          << "  feasible=" << (hardFeasible ? "YES" : "NO")
                          << "  time=" << elapsed << "s\n";

                // Output file: include suffixes when in sweep modes.
                std::string weightSuffix     = cfg.runTsvSweep
                    ? "_w" + std::to_string(static_cast<int>(tsvW))
                    : "";
                std::string constraintSuffix = (hardTsvOn && cfg.runConstraintSweep)
                    ? "_t" + std::to_string(maxTsvB)
                    : "";
                std::string outFile = stem + "_" + run.name + weightSuffix + constraintSuffix + ".out";
                std::string outPath = outputDir + "/" + outFile;
                writeResult(outPath, problem, bestPl, bestCost, tsvW, run.name);
                std::cout << "  [" << run.name << "] saved: " << outPath << "\n";

                results.push_back({
                    stem,
                    benchmarkGroup,
                    run.name,
                    "SA",
                    problem.numLayers,
                    n,
                    static_cast<int>(problem.nets.size()),
                    bestPl.bboxWidth,
                    bestPl.bboxHeight,
                    bestPl.bboxArea,
                    bestCost,
                    wirelength,
                    tsvCount,
                    tsvW,
                    outlineSat,
                    elapsed,
                    outFile,
                    thermalRaw,
                    cfg.usePowerThermal,
                    hardTsvOn,
                    hardTsvOn ? maxTsvB : -1LL,
                    critWLOn,
                    critWLOn ? cfg.maxCriticalWL : -1.0,
                    critWL,
                    hardFeasible
                });
            }
        }
    }

    return results;
}

// ── main ──────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    try {
        const std::string inputDir   = (argc > 1) ? argv[1] : "input_pa2";
        const std::string outputDir  = (argc > 2) ? argv[2] : "output_pa2";
        const std::string configPath = "config.txt";

        Config cfg = loadConfig(configPath);
        std::cout << "Config: " << configPath << "\n"
                  << "  lambda_outline           = " << cfg.lambdaOutline     << "\n"
                  << "  lambda_wirelength        = " << cfg.lambdaWirelength  << "\n"
                  << "  lambda_tsv               = " << cfg.lambdaTSV         << "\n"
                  << "  lambda_thermal           = " << cfg.lambdaThermal     << "\n"
                  << "  hard_outline             = " << (cfg.hardOutline ? "yes" : "no") << "\n"
                  << "  target_utilization       = " << cfg.targetUtilization << "\n"
                  << "  num_layers               = " << (cfg.numLayers > 0
                                                         ? std::to_string(cfg.numLayers)
                                                         : "auto") << "\n"
                  << "  run_tsv_sweep            = " << (cfg.runTsvSweep ? "yes" : "no") << "\n"
                  << "  use_hard_tsv             = " << (cfg.useHardTSV ? "yes" : "no") << "\n"
                  << "  max_tsv                  = " << cfg.maxTSV << "\n"
                  << "  use_critical_wirelength  = " << (cfg.useCriticalWL ? "yes" : "no") << "\n"
                  << "  max_critical_wirelength  = " << cfg.maxCriticalWL << "\n"
                  << "  run_constraint_sweep     = " << (cfg.runConstraintSweep ? "yes" : "no") << "\n"
                  << "  use_power_thermal        = " << (cfg.usePowerThermal ? "yes (net-degree)" : "no (area proxy)") << "\n";

        if (!fs::exists(inputDir)) {
            std::cerr << "Input directory not found: " << inputDir << "\n";
            return 1;
        }
        fs::create_directories(outputDir);

        std::vector<fs::path> blockFiles;
        for (const auto& entry : fs::directory_iterator(inputDir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".block")
                blockFiles.push_back(entry.path());
        }
        std::sort(blockFiles.begin(), blockFiles.end());

        if (blockFiles.empty()) {
            std::cerr << "No .block files found in " << inputDir << "\n";
            return 1;
        }

        std::vector<RunResult> allResults;

        for (const auto& blockPath : blockFiles) {
            const std::string stem     = blockPath.stem().string();
            const fs::path    netsPath = fs::path(inputDir) / (stem + ".nets");

            std::cout << "\n===== " << stem << " =====\n";

            if (!fs::exists(netsPath)) {
                std::cout << "  Skipping: missing nets file " << netsPath.string() << "\n";
                continue;
            }

            Problem problem = Parser::parseProblem(blockPath.string(),
                                                   netsPath.string());

            const std::string group = detectGroup(stem);

            // Layer count priority: (1) name hint, (2) config, (3) auto-K.
            int nameHint = detectLayersFromName(stem);
            long long totalModuleArea = 0;
            for (const auto& m : problem.modules)
                totalModuleArea += static_cast<long long>(m.width) * m.height;

            if (nameHint > 0) {
                problem.numLayers = nameHint;
            } else if (cfg.numLayers > 0) {
                problem.numLayers = cfg.numLayers;
            } else {
                double fpArea = static_cast<double>(problem.outlineWidth)
                              * problem.outlineHeight
                              * cfg.targetUtilization;
                problem.numLayers = (fpArea > 0.0)
                    ? std::max(1, static_cast<int>(
                          std::ceil(static_cast<double>(totalModuleArea) / fpArea)))
                    : 1;
            }

            long long capacity = static_cast<long long>(problem.numLayers)
                               * problem.outlineWidth * problem.outlineHeight;
            double utilPct = (capacity > 0)
                           ? 100.0 * totalModuleArea / capacity : 0.0;

            std::cout << "  group="      << group
                      << "  modules="    << problem.modules.size()
                      << "  nets="       << problem.nets.size()
                      << "  layers="     << problem.numLayers
                      << "  outline="    << problem.outlineWidth << "x" << problem.outlineHeight
                      << "  util="       << std::fixed << std::setprecision(1) << utilPct << "%\n";

            if (totalModuleArea > capacity)
                std::cerr << "  WARNING: modules cannot fit — increase num_layers or lower target_utilization\n";

            auto benchResults = runBenchmark(problem, stem, group, outputDir, cfg);
            allResults.insert(allResults.end(), benchResults.begin(), benchResults.end());
        }

        const std::string csvPath = outputDir + "/results_summary.csv";
        writeSummaryCSV(csvPath, allResults);
        std::cout << "\nSummary written: " << csvPath << "\n";
        std::cout << "All benchmarks done.\n";
        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return 1;
    }
}
