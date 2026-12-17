/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../IdfFile.hpp"
#include "../IdfObject.hpp"
#include "../../core/Assert.hpp"

#include <utilities/idd/IddEnums.hxx>

#include <fmt/format.h>

#include <sstream>

using namespace openstudio;

// Create an OpenStudio IdfFile with a Version object and n OS:Space objects
IdfFile setUpIdfFileWithNSpaces(size_t n) {
  IdfFile idfFile(IddFileType::OpenStudio);
  OS_ASSERT(idfFile.versionObject());
  for (size_t i = 0; i < n; ++i) {
    IdfObject obj(IddObjectType::OS_Space);
    obj.setName(fmt::format("Space {}", i + 1));
    idfFile.addObject(obj);
  }
  return idfFile;
}

static void BM_IdfFileNumObjects(benchmark::State& state) {
  IdfFile idfFile = setUpIdfFileWithNSpaces(state.range(0));
  for (auto _ : state) {
    benchmark::DoNotOptimize(idfFile.numObjects());
  }
  state.SetComplexityN(state.range(0));
}

static void BM_IdfFileEmpty(benchmark::State& state) {
  IdfFile idfFile = setUpIdfFileWithNSpaces(state.range(0));
  for (auto _ : state) {
    benchmark::DoNotOptimize(idfFile.empty());
  }
  state.SetComplexityN(state.range(0));
}

static void BM_IdfFileObjects(benchmark::State& state) {
  IdfFile idfFile = setUpIdfFileWithNSpaces(state.range(0));
  for (auto _ : state) {
    std::vector<IdfObject> objects = idfFile.objects();
    benchmark::DoNotOptimize(objects);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_IdfFileGetObjectsByType(benchmark::State& state) {
  IdfFile idfFile = setUpIdfFileWithNSpaces(state.range(0));
  for (auto _ : state) {
    std::vector<IdfObject> objects = idfFile.getObjectsByType(IddObjectType::OS_Space);
    benchmark::DoNotOptimize(objects);
  }
  state.SetComplexityN(state.range(0));
}

// Serialize to a string, which is what IdfFile::save does (minus the file IO)
static void BM_IdfFilePrint(benchmark::State& state) {
  IdfFile idfFile = setUpIdfFileWithNSpaces(state.range(0));
  for (auto _ : state) {
    std::stringstream ss;
    idfFile.print(ss);
    benchmark::DoNotOptimize(ss);
  }
  state.SetComplexityN(state.range(0));
}

BENCHMARK(BM_IdfFileNumObjects)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_IdfFileEmpty)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_IdfFileObjects)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_IdfFileGetObjectsByType)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_IdfFilePrint)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
