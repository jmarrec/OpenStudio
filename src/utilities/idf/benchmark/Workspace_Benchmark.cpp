/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../WorkspaceExtensibleGroup.hpp"
#include "../IdfFile.hpp"
#include "../IdfObject.hpp"
#include "../Workspace.hpp"
#include "../WorkspaceObject.hpp"
#include "../WorkspaceObject_Impl.hpp"
#include "../ValidityEnums.hpp"
#include "../../core/Enum.hpp"
#include "../../core/Optional.hpp"
#include "../../core/Assert.hpp"

#include "../../idd/IddEnums.hpp"
#include <utilities/idd/IddEnums.hxx>
#include <utilities/idd/IddFactory.hxx>

#include <fmt/format.h>

using namespace openstudio;

// Create a Workspace with 2 objects of every object type that has a name + N spaces
Workspace setUpWorkspaceWithNObjectsOfEveryType(size_t n) {
  Workspace w(StrictnessLevel::Draft, IddFileType::OpenStudio);

  auto osIddFile = openstudio::IddFactory::instance().getIddFile(openstudio::IddFileType::OpenStudio);

  for (const IddObject& iddObject : osIddFile.objects()) {
    auto iddObjectType = iddObject.type();
    if (auto index_ = iddObject.nameFieldIndex()) {
      for (size_t i = 0; i < 2; ++i) {
        auto obj = w.addObject(IdfObject(iddObjectType)).get();
      }
    }
  }

  // And we add N Spaces
  for (size_t i = 0; i < n; ++i) {
    w.addObject(IdfObject(IddObjectType::OS_Space)).get();
  }

  // std::cout << "Workspace has " << w.objects().size() << " objects" << '\n';

  return w;
}

// Make n OS:Schedule:Constant IdfObjects named '{baseName} {offset + 1}', '{baseName} {offset + 2}', ...
std::vector<IdfObject> makeScheduleConstants(size_t n, const std::string& baseName = "Schedule Constant", size_t offset = 0) {
  std::vector<IdfObject> result;
  result.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    IdfObject obj(IddObjectType::OS_Schedule_Constant);
    obj.setName(fmt::format("{} {}", baseName, offset + i + 1));
    obj.setDouble(3, 1.0);  // Value, required-field
    result.push_back(obj);
  }
  return result;
}

// Make n OS:Space IdfObjects named 'Space 1', 'Space 2', ...
std::vector<IdfObject> makeSpaces(size_t n) {
  std::vector<IdfObject> result;
  result.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    IdfObject obj(IddObjectType::OS_Space);
    obj.setName(fmt::format("Space {}", i + 1));
    result.push_back(obj);
  }
  return result;
}

// Create an OpenStudio Workspace with n objects, bulk added via addObjects without checking names (much faster than adding them one at a time).
// sameType = true: n OS:Schedule:Constant (which share the 'ScheduleNames' reference with the ones the AddObjects benchmarks add)
// sameType = false: n OS:Space (unrelated to OS:Schedule:Constant)
Workspace setUpWorkspaceWithNObjects(size_t n, bool sameType) {
  Workspace w(StrictnessLevel::Draft, IddFileType::OpenStudio);
  const auto objects = sameType ? makeScheduleConstants(n) : makeSpaces(n);
  // checkNames = false: the names are unique by construction, and checking them is O(N^2) (it's the very thing #5340 is about)
  OS_ASSERT(w.addObjects(objects, false).size() == n);
  return w;
}

static void BM_WorkspaceSetNameWithChecks(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjectsOfEveryType(state.range(0));

  const bool checkValidity = true;

  // Not part of what we want to measure
  std::vector<WorkspaceObject> spaces = w.getObjectsByType(IddObjectType::OS_Space);

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    for (auto& obj : spaces) {
      obj.getImpl<openstudio::detail::WorkspaceObject_Impl>()->setName("my object", checkValidity);
    }
  }

  state.SetComplexityN(state.range(0));
}

// Not even checking Validity...
static void BM_WorkspaceSetNameWithoutAnyChecks(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjectsOfEveryType(state.range(0));

  const bool checkValidity = false;

  // Not part of what we want to measure
  std::vector<WorkspaceObject> spaces = w.getObjectsByType(IddObjectType::OS_Space);

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    for (auto& obj : spaces) {
      obj.getImpl<openstudio::detail::WorkspaceObject_Impl>()->setName("my object", checkValidity);
    }
  }

  state.SetComplexityN(state.range(0));
}

// Calculate complexity
BENCHMARK(BM_WorkspaceSetNameWithChecks)->Unit(benchmark::kMillisecond)->RangeMultiplier(8)->Range(2, 2048)->Complexity();

BENCHMARK(BM_WorkspaceSetNameWithoutAnyChecks)->Unit(benchmark::kMillisecond)->RangeMultiplier(8)->Range(2, 2048)->Complexity();

// Add K = 64 objects to a Workspace that already has N objects. This is what GitHub issue #5340 is about: it gets slower as N grows.
// The Workspace is set up once, and the K objects are removed (with timing paused) at the end of each iteration, so every iteration starts at N
// Arg 'sameType': 1 = the N existing objects are OS:Schedule:Constant like the added ones, 0 = they are OS:Space
// We add them with a name that doesn't conflict, so this measures the checks, not the renaming
static void BM_WorkspaceAddObjects(benchmark::State& state) {
  constexpr size_t k = 64;
  const auto n = static_cast<size_t>(state.range(0));
  Workspace w = setUpWorkspaceWithNObjects(n, state.range(1) != 0);
  const std::vector<IdfObject> toAdd = makeScheduleConstants(k, "New Schedule Constant");

  std::vector<Handle> added;
  added.reserve(k);

  for (auto _ : state) {
    for (const auto& idfObject : toAdd) {
      added.push_back(w.addObject(idfObject)->handle());
    }

    state.PauseTiming();
    OS_ASSERT(w.removeObjects(added));
    added.clear();
    state.ResumeTiming();
  }

  state.SetComplexityN(state.range(0));
}

// Same as BM_WorkspaceAddObjects but adding all K objects with a single Workspace::addObjects call
static void BM_WorkspaceAddObjectsBulk(benchmark::State& state) {
  constexpr size_t k = 64;
  const auto n = static_cast<size_t>(state.range(0));
  Workspace w = setUpWorkspaceWithNObjects(n, state.range(1) != 0);
  const std::vector<IdfObject> toAdd = makeScheduleConstants(k, "New Schedule Constant");

  for (auto _ : state) {
    std::vector<WorkspaceObject> added = w.addObjects(toAdd);

    state.PauseTiming();
    OS_ASSERT(added.size() == k);
    std::vector<Handle> handles;
    handles.reserve(k);
    for (const auto& obj : added) {
      handles.push_back(obj.handle());
    }
    OS_ASSERT(w.removeObjects(handles));
    added.clear();
    state.ResumeTiming();
  }

  state.SetComplexityN(state.range(0));
}

// Queries on a Workspace with N OS:Space objects

static void BM_WorkspaceNumObjects(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  for (auto _ : state) {
    benchmark::DoNotOptimize(w.numObjects());
  }
  state.SetComplexityN(state.range(0));
}

// Arg 'sorted': 0 or 1
static void BM_WorkspaceObjects(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  const bool sorted = state.range(1) != 0;
  for (auto _ : state) {
    std::vector<WorkspaceObject> objects = w.objects(sorted);
    benchmark::DoNotOptimize(objects);
  }
  state.SetComplexityN(state.range(0));
}

// Arg 'sorted': 0 or 1
static void BM_WorkspaceHandles(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  const bool sorted = state.range(1) != 0;
  for (auto _ : state) {
    std::vector<Handle> handles = w.handles(sorted);
    benchmark::DoNotOptimize(handles);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_WorkspaceGetObjectsByType(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  for (auto _ : state) {
    std::vector<WorkspaceObject> objects = w.getObjectsByType(IddObjectType::OS_Space);
    benchmark::DoNotOptimize(objects);
  }
  state.SetComplexityN(state.range(0));
}

// getObjectByTypeAndName copies all the objects of that type in a vector, then scans it and returns at the first match. The order of that vector
// comes from a hash map keyed on the (random) handles, so where a given name sits differs on every run (and between container implementations).

// Look up a name that doesn't exist: always a full scan, independent of the order, so this is the one to compare across builds
static void BM_WorkspaceGetObjectByTypeAndName_Missing(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  const std::string name("A Space that does not exist");
  for (auto _ : state) {
    boost::optional<WorkspaceObject> object = w.getObjectByTypeAndName(IddObjectType::OS_Space, name);
    OS_ASSERT(!object);
    benchmark::DoNotOptimize(object);
  }
  state.SetComplexityN(state.range(0));
}

// Look up 16 existing names spread across 1..N (time is for the 16 lookups): averages out the random position of a single name
static void BM_WorkspaceGetObjectByTypeAndName_Found(benchmark::State& state) {
  constexpr size_t nLookups = 16;
  const auto n = static_cast<size_t>(state.range(0));
  Workspace w = setUpWorkspaceWithNObjects(n, false);
  std::vector<std::string> names;
  names.reserve(nLookups);
  for (size_t i = 0; i < nLookups; ++i) {
    names.push_back(fmt::format("Space {}", i * n / nLookups + 1));
  }
  for (auto _ : state) {
    for (const auto& name : names) {
      boost::optional<WorkspaceObject> object = w.getObjectByTypeAndName(IddObjectType::OS_Space, name);
      OS_ASSERT(object);
      benchmark::DoNotOptimize(object);
    }
  }
  state.SetComplexityN(state.range(0));
}

static void BM_WorkspaceToIdfFile(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  for (auto _ : state) {
    IdfFile idfFile = w.toIdfFile();
    benchmark::DoNotOptimize(idfFile);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_WorkspaceClone(benchmark::State& state) {
  Workspace w = setUpWorkspaceWithNObjects(state.range(0), false);
  for (auto _ : state) {
    Workspace clone = w.clone();
    benchmark::DoNotOptimize(clone);
  }
  state.SetComplexityN(state.range(0));
}

// Construct an empty Workspace (this includes reserving the internal maps)
static void BM_WorkspaceConstructEmpty(benchmark::State& state) {
  for (auto _ : state) {
    Workspace w(StrictnessLevel::Draft, IddFileType::OpenStudio);
    benchmark::DoNotOptimize(w);
  }
}

BENCHMARK(BM_WorkspaceAddObjects)->Unit(benchmark::kMillisecond)->ArgNames({"N", "sameType"})->ArgsProduct({{64, 256, 1024, 4096, 16384}, {0, 1}});
BENCHMARK(BM_WorkspaceAddObjectsBulk)
  ->Unit(benchmark::kMillisecond)
  ->ArgNames({"N", "sameType"})
  ->ArgsProduct({{64, 256, 1024, 4096, 16384}, {0, 1}});

BENCHMARK(BM_WorkspaceNumObjects)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_WorkspaceObjects)->Unit(benchmark::kMicrosecond)->ArgNames({"N", "sorted"})->ArgsProduct({{64, 1024, 16384}, {0, 1}});
BENCHMARK(BM_WorkspaceHandles)->Unit(benchmark::kMicrosecond)->ArgNames({"N", "sorted"})->ArgsProduct({{64, 1024, 16384}, {0, 1}});
BENCHMARK(BM_WorkspaceGetObjectsByType)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_WorkspaceGetObjectByTypeAndName_Missing)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_WorkspaceGetObjectByTypeAndName_Found)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_WorkspaceToIdfFile)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_WorkspaceClone)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_WorkspaceConstructEmpty)->Unit(benchmark::kMicrosecond);
