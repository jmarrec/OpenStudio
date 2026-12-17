/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../ForwardTranslator.hpp"

#include "../../model/Model.hpp"
#include "../../model/Space.hpp"
#include "../../model/ThermalZone.hpp"

#include "../../utilities/core/Assert.hpp"
#include "../../utilities/geometry/Point3d.hpp"

#include "../../utilities/core/Logger.hpp"
#include "../../utilities/core/FileLogSink.hpp"
#include "../../utilities/idf/Workspace.hpp"

using namespace openstudio;
using namespace openstudio::model;
using namespace openstudio::energyplus;

// Translate the exampleModel once per iteration, reusing the same ForwardTranslator
// Arg: 0 = translate Spaces, 1 = setExcludeSpaceTranslation(true)
static void BM_FT_ExampleModel_sameFT(benchmark::State& state) {

  FileLogSink logFile(toPath("./ForwardTranslator_Benchmark.log"));
  logFile.setLogLevel(Error);
  openstudio::Logger::instance().standardOutLogger().disable();

  Model model = exampleModel();

  ForwardTranslator forwardTranslator;
  forwardTranslator.setExcludeSpaceTranslation(state.range(0) != 0);

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    Workspace workspace = forwardTranslator.translateModel(model);
    benchmark::DoNotOptimize(workspace);
  }
}

// Translate the exampleModel once per iteration, with a new ForwardTranslator each time
// Arg: 0 = translate Spaces, 1 = setExcludeSpaceTranslation(true)
static void BM_FT_ExampleModel_newFT(benchmark::State& state) {

  FileLogSink logFile(toPath("./ForwardTranslator_Benchmark.log"));
  logFile.setLogLevel(Error);
  openstudio::Logger::instance().standardOutLogger().disable();

  Model model = exampleModel();

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    ForwardTranslator forwardTranslator;
    forwardTranslator.setExcludeSpaceTranslation(state.range(0) != 0);
    Workspace workspace = forwardTranslator.translateModel(model);
    benchmark::DoNotOptimize(workspace);
  }
}

BENCHMARK(BM_FT_ExampleModel_newFT)->Unit(benchmark::kMillisecond)->ArgName("excludeSpaceTranslation")->Arg(0)->Arg(1);

BENCHMARK(BM_FT_ExampleModel_sameFT)->Unit(benchmark::kMillisecond)->ArgName("excludeSpaceTranslation")->Arg(0)->Arg(1);

// Model with N Spaces (stacked 10x10 m boxes, from floor prints, so 6 surfaces each), each in its own ThermalZone
Model makeModelWithNSpaces(size_t nSpaces) {
  Model m;
  constexpr double floorHeight = 3.0;
  double zOrigin = 0.0;
  for (size_t i = 0; i < nSpaces; ++i) {
    const std::vector<Point3d> floorPrint{{0, 0, zOrigin}, {0, 10, zOrigin}, {10, 10, zOrigin}, {10, 0, zOrigin}};
    auto space_ = Space::fromFloorPrint(floorPrint, floorHeight, m);
    OS_ASSERT(space_);
    ThermalZone z(m);
    space_->setThermalZone(z);
    zOrigin += floorHeight;
  }
  return m;
}

// Translate a Model with N Spaces/ThermalZones once per iteration, to see how the ForwardTranslator scales with the model size
static void BM_FT_ModelWithNSpaces(benchmark::State& state) {

  FileLogSink logFile(toPath("./ForwardTranslator_Benchmark.log"));
  logFile.setLogLevel(Error);
  openstudio::Logger::instance().standardOutLogger().disable();

  Model model = makeModelWithNSpaces(state.range(0));

  for (auto _ : state) {
    ForwardTranslator forwardTranslator;
    Workspace workspace = forwardTranslator.translateModel(model);
    benchmark::DoNotOptimize(workspace);
  }

  state.SetComplexityN(state.range(0));
}

BENCHMARK(BM_FT_ModelWithNSpaces)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(16, 1024)->Complexity();
