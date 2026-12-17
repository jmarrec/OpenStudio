/***********************************************************************************************************************
*  OpenStudio(R), Copyright (c) Alliance for Energy Innovation, LLC.
*  See also https://openstudio.net/license
***********************************************************************************************************************/

#include <benchmark/benchmark.h>

#include "../Model.hpp"

#include "../BoilerHotWater.hpp"
#include "../ChillerElectricEIR.hpp"
#include "../CoilHeatingWater.hpp"
#include "../Node.hpp"
#include "../PlantLoop.hpp"
#include "../PumpVariableSpeed.hpp"
#include "../Schedule.hpp"
#include "../ScheduleConstant.hpp"
#include "../SetpointManagerScheduled.hpp"

using namespace openstudio;
using namespace openstudio::model;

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
