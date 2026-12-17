/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../Model.hpp"
#include "../Model_Impl.hpp"

#include "../BoilerHotWater.hpp"
#include "../ChillerElectricEIR.hpp"
#include "../CoilHeatingWater.hpp"
#include "../Node.hpp"
#include "../PlantLoop.hpp"
#include "../PumpVariableSpeed.hpp"
#include "../Schedule.hpp"
#include "../ScheduleConstant.hpp"
#include "../SetpointManagerScheduled.hpp"
#include "../Space.hpp"
#include "../Space_Impl.hpp"

#include "../../utilities/core/Assert.hpp"
#include "../../utilities/core/Filesystem.hpp"
#include "../../utilities/idf/IdfFile.hpp"
#include "../../utilities/idf/IdfObject.hpp"
#include "../../utilities/idf/ValidityEnums.hpp"
#include "../../utilities/idf/WorkspaceObject.hpp"

#include <utilities/idd/IddEnums.hxx>

#include <fmt/format.h>

using namespace openstudio;
using namespace openstudio::model;

// Create a Model with n objects, bulk added via addObjects without checking names (much faster than adding them one at a time).
// sameType = true: n ScheduleConstant named 'Schedule Constant 1', 'Schedule Constant 2', ... like the ScheduleConstant(model) constructor names them
// sameType = false: n Spaces (unrelated to ScheduleConstant)
Model setUpModelWithNObjects(size_t n, bool sameType) {
  std::vector<IdfObject> objects;
  objects.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    if (sameType) {
      IdfObject obj(IddObjectType::OS_Schedule_Constant);
      obj.setName(fmt::format("Schedule Constant {}", i + 1));
      obj.setDouble(3, 1.0);  // Value, required-field
      objects.push_back(obj);
    } else {
      IdfObject obj(IddObjectType::OS_Space);
      obj.setName(fmt::format("Space {}", i + 1));
      objects.push_back(obj);
    }
  }
  Model m;
  // checkNames = false: the names are unique by construction, and checking them is O(N^2) (it's the very thing #5340 is about)
  OS_ASSERT(m.addObjects(objects, false).size() == n);
  return m;
}

// Each iteration starts from a fresh, empty Model, so the time measured is the total time to add N objects to an empty model,
// and the Complexity() fit is meaningful: if adding one object is O(N), the total is O(N^2).
// The Model is (re)created while timing is paused: Model is a handle (shared_ptr to Model_Impl), so 'm = Model()' also destroys
// the previous iteration's model while paused

// Make N boilers
static void BM_AddObjects(benchmark::State& state) {

  const auto n = state.range(0);
  Model m;

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    state.PauseTiming();
    m = Model();
    state.ResumeTiming();

    for (int64_t i = 0; i < n; ++i) {
      BoilerHotWater{m};
    }
  }

  state.SetComplexityN(n);
}

// Make N plant loops, each with a pump, a setpoint manager, a boiler and a chiller on the supply side and 5 coils on the demand side
// (167 objects per loop)
static void BM_SetUpPlantLoop(benchmark::State& state) {

  const auto n = state.range(0);
  Model m;

  // Code inside this loop is measured repeatedly
  for (auto _ : state) {
    state.PauseTiming();
    m = Model();
    Schedule alwaysOn = m.alwaysOnDiscreteSchedule();
    state.ResumeTiming();

    for (int64_t i = 0; i < n; ++i) {
      PlantLoop p(m);

      PumpVariableSpeed pump(m);
      Node supplyInletNode = p.supplyInletNode();
      pump.addToNode(supplyInletNode);

      Node supplyOutletNode = p.supplyOutletNode();
      ScheduleConstant tempSch(m);
      tempSch.setValue(40);
      SetpointManagerScheduled spm(m, tempSch);
      spm.addToNode(supplyOutletNode);

      BoilerHotWater b(m);
      p.addSupplyBranchForComponent(b);

      ChillerElectricEIR ch(m);
      p.addSupplyBranchForComponent(ch);

      for (int j = 0; j < 5; ++j) {
        CoilHeatingWater coil(m, alwaysOn);
        p.addDemandBranchForComponent(coil);
      }
    }
  }

  state.SetComplexityN(n);
}

BENCHMARK(BM_AddObjects)->Unit(benchmark::kMillisecond)->RangeMultiplier(2)->Range(8, 4096)->Complexity();

// Old measurements (2022): 128 took 14 s, 512 about 300 s, 1024 20 min
// 'y[ms] = 1.156580334046908*x**2 + -72.31709114930806*x + 1397.3555792110117'
BENCHMARK(BM_SetUpPlantLoop)->Unit(benchmark::kMillisecond)->RangeMultiplier(2)->Range(1, 128)->Complexity();

// Add K = 64 ScheduleConstant (via the ScheduleConstant(model) constructor) to a Model that already has N objects.
// This is what GitHub issue #5340 is about: it gets slower as N grows.
// The Model is set up once, and the K objects are removed (with timing paused) at the end of each iteration, so every iteration starts at N
// Arg 'sameType': 1 = the N existing objects are ScheduleConstant like the added ones, 0 = they are Spaces
// Arg 'noneFastNaming': 0 = the Model defaults (StrictnessLevel::Draft), 1 = StrictnessLevel::None + setFastNaming(true), like the C# example in #5340
static void BM_ModelAddObjects(benchmark::State& state) {
  constexpr size_t k = 64;
  const auto n = static_cast<size_t>(state.range(0));
  Model m = setUpModelWithNObjects(n, state.range(1) != 0);
  if (state.range(2) != 0) {
    m.setStrictnessLevel(StrictnessLevel::None);
    m.setFastNaming(true);
  }

  std::vector<Handle> added;
  added.reserve(k);

  for (auto _ : state) {
    for (size_t i = 0; i < k; ++i) {
      added.push_back(ScheduleConstant(m).handle());
    }

    state.PauseTiming();
    OS_ASSERT(m.removeObjects(added));
    added.clear();
    state.ResumeTiming();
  }

  state.SetComplexityN(state.range(0));
}

// Queries on a Model with N Spaces

// Arg 'sorted': 0 or 1
static void BM_ModelModelObjects(benchmark::State& state) {
  Model m = setUpModelWithNObjects(state.range(0), false);
  const bool sorted = state.range(1) != 0;
  for (auto _ : state) {
    std::vector<ModelObject> objects = m.modelObjects(sorted);
    benchmark::DoNotOptimize(objects);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_ModelGetConcreteModelObjects(benchmark::State& state) {
  Model m = setUpModelWithNObjects(state.range(0), false);
  for (auto _ : state) {
    std::vector<Space> spaces = m.getConcreteModelObjects<Space>();
    benchmark::DoNotOptimize(spaces);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_ModelClone(benchmark::State& state) {
  Model m = setUpModelWithNObjects(state.range(0), false);
  for (auto _ : state) {
    Model clone = m.clone().cast<Model>();
    benchmark::DoNotOptimize(clone);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_ModelToIdfFile(benchmark::State& state) {
  Model m = setUpModelWithNObjects(state.range(0), false);
  for (auto _ : state) {
    IdfFile idfFile = m.toIdfFile();
    benchmark::DoNotOptimize(idfFile);
  }
  state.SetComplexityN(state.range(0));
}

static void BM_ModelSave(benchmark::State& state) {
  Model m = setUpModelWithNObjects(state.range(0), false);
  const path osmPath = toPath(fmt::format("./Model_Benchmark_Save_{}.osm", state.range(0)));
  for (auto _ : state) {
    OS_ASSERT(m.save(osmPath, true));
  }
  openstudio::filesystem::remove(osmPath);
  state.SetComplexityN(state.range(0));
}

static void BM_ModelLoad(benchmark::State& state) {
  const path osmPath = toPath(fmt::format("./Model_Benchmark_Load_{}.osm", state.range(0)));
  {
    Model m = setUpModelWithNObjects(state.range(0), false);
    OS_ASSERT(m.save(osmPath, true));
  }
  for (auto _ : state) {
    boost::optional<Model> m_ = Model::load(osmPath);
    OS_ASSERT(m_);
    benchmark::DoNotOptimize(m_);
  }
  openstudio::filesystem::remove(osmPath);
  state.SetComplexityN(state.range(0));
}

// Construct an empty Model
static void BM_ModelConstructEmpty(benchmark::State& state) {
  for (auto _ : state) {
    Model m;
    benchmark::DoNotOptimize(m);
  }
}

BENCHMARK(BM_ModelAddObjects)
  ->Unit(benchmark::kMillisecond)
  ->ArgNames({"N", "sameType", "noneFastNaming"})
  ->ArgsProduct({{64, 256, 1024, 4096, 16384}, {0, 1}, {0, 1}});

BENCHMARK(BM_ModelModelObjects)->Unit(benchmark::kMicrosecond)->ArgNames({"N", "sorted"})->ArgsProduct({{64, 1024, 16384}, {0, 1}});
BENCHMARK(BM_ModelGetConcreteModelObjects)->Unit(benchmark::kMicrosecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_ModelClone)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_ModelToIdfFile)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_ModelSave)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_ModelLoad)->Unit(benchmark::kMillisecond)->RangeMultiplier(4)->Range(64, 16384)->Complexity();
BENCHMARK(BM_ModelConstructEmpty)->Unit(benchmark::kMicrosecond);
