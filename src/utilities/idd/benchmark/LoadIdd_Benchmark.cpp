/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../IddFile_Impl.hpp"
#include "../../core/Filesystem.hpp"
#include "../../core/Assert.hpp"

#include <resources.hxx>

using namespace openstudio;

static void BM_LoadIdd(benchmark::State& state, const std::string& testCase) {

  const path iddPath = resourcesPath() / toPath(testCase);
  OS_ASSERT(openstudio::filesystem::is_regular_file(iddPath));

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    openstudio::filesystem::ifstream inFile(iddPath);
    std::shared_ptr<openstudio::detail::IddFile_Impl> iddFileImpl_ptr = openstudio::detail::IddFile_Impl::load(inFile);
    OS_ASSERT(iddFileImpl_ptr);
    benchmark::DoNotOptimize(iddFileImpl_ptr);
  }
}

BENCHMARK_CAPTURE(BM_LoadIdd, EnergyPlus, std::string("energyplus/ProposedEnergy+.idd"))->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_LoadIdd, OpenStudio, std::string("model/OpenStudio.idd"))->Unit(benchmark::kMillisecond);
