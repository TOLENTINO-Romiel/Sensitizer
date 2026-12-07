#pragma once
struct VL53L0X {int last_status=0;uint16_t reading=400;void setTimeout(int){}bool init(){return true;}bool setMeasurementTimingBudget(long){return true;}uint16_t readRangeSingleMillimeters(){return reading;}bool timeoutOccurred(){return false;}};
