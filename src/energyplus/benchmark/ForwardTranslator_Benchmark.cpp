/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../ForwardTranslator.hpp"

#include "../../model/Model.hpp"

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
