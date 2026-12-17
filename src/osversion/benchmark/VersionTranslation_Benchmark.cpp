/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../VersionTranslator.hpp"
#include "../../model/Model.hpp"
#include "../../utilities/core/Assert.hpp"
#include "../../utilities/core/Filesystem.hpp"

#include <resources.hxx>

#include <OpenStudio.hxx>

#include <set>
#include <string>

using namespace openstudio;

static void BM_VT(benchmark::State& state, const std::string& testCase) {

  const path modelPath = resourcesPath() / toPath(testCase);
  OS_ASSERT(openstudio::filesystem::is_regular_file(modelPath));

  // Warm up: the VersionTranslator loads and caches the IDD files of the older versions the first time it needs them, so whichever benchmark ran first
  // used to pay for that (and with random interleaving, that's a different one every time). Translate each model once, untimed, the first time we see it.
  static std::set<std::string> warmedUp;
  if (warmedUp.insert(testCase).second) {
    osversion::VersionTranslator translator;
    const model::OptionalModel warmUpResult = translator.loadModel(modelPath);  // Not inside OS_ASSERT: no side effects in asserts
    OS_ASSERT(warmUpResult);
  }

  for (auto _ : state) {
    osversion::VersionTranslator translator;
    model::OptionalModel result = translator.loadModel(modelPath);
    OS_ASSERT(result);
    benchmark::DoNotOptimize(result);
  }
}

BENCHMARK_CAPTURE(BM_VT, example_1_13_4, std::string("osversion/1_13_4/example.osm"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_VT, example_1_14_0, std::string("osversion/1_14_0/example.osm"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_VT, Windows_Complete, std::string("model/7-7_Windows_Complete.osm"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_VT, Model12, std::string("model/15023_Model12.osm"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_VT, floorplan_school, std::string("model/floorplan_school.osm"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_VT, CONTAMTemplate, std::string("contam/CONTAMTemplate.osm"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_VT, seb, std::string("Examples/compact_osw/files/seb.osm"))->Unit(benchmark::kMillisecond);
