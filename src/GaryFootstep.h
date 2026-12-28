#ifndef GARY_FOOTSTEP_H
#define GARY_FOOTSTEP_H

// GaryFootstep: detects steps from a pressure sensor (or any analog signal that rises when
// something lands). Generalized from audio-trigger's FootStepDetector.
//
// It learns a baseline, then watches for "planted -> lifted -> planted again":
//
//   ADAPTING   collect `calibrationSamples` readings to learn the baseline
//   PLANTED    reading is near baseline; baseline drifts slowly toward the reading
//   LIFTED     reading fell below liftedPercent of baseline
//   (step)     reading rose above plantedPercent of baseline: update() returns true
//
// Because the thresholds are percentages of a moving baseline, it keeps working when the
// sensor drifts, or when a different person stands on it.
//
//   GaryFootstep left;
//   int reading = analogRead(36);
//   if (left.update(reading)) { /* step! */ }

#include <Arduino.h>
#include <stdio.h>
#include <functional>

class GaryFootstep {
 public:
  enum State { ADAPTING, PLANTED, LIFTED, STEPPING };

  struct Config {
    unsigned long minStepIntervalMs;  // ignore steps closer together than this
    uint16_t calibrationSamples;      // readings used to learn the first baseline
    float decay;                      // baseline smoothing, closer to 1 = slower
    uint8_t plantedPercent;           // step threshold, % of baseline (115 = 15% above)
    uint8_t liftedPercent;            // lift threshold, % of baseline (75 = 25% below)
    int adcMax;                       // 4095 for the ESP32 12-bit ADC
    Config()
        : minStepIntervalMs(200), calibrationSamples(250), decay(0.99f),
          plantedPercent(115), liftedPercent(75), adcMax(4095) {}
  };

  explicit GaryFootstep(const char* name = "Foot", const Config& cfg = Config())
      : _name(name), _cfg(cfg) {
    reset();
  }

  // Called once each time the baseline has been learned (after construction, and after reset()).
  void onCalibrated(const std::function<void(int baseline)>& cb) { _onCalibrated = cb; }

  // Feed one reading. Returns true on the reading where a step lands.
  bool update(int reading) {
    switch (_state) {
      case ADAPTING:
        _sum += reading;
        if (++_count >= _cfg.calibrationSamples) {
          _baseline = (float)_sum / (float)_count;
          _state = PLANTED;
          recomputeThresholds();
          if (_onCalibrated) _onCalibrated((int)_baseline);
        }
        return false;

      case PLANTED:
        if (_baseline < 10.0f) _baseline = (float)reading;  // recover from a dead/zero baseline
        if (reading < _lifted) {
          _state = LIFTED;
        } else {
          drift(reading);
        }
        break;

      case LIFTED:
        if (reading > _planted) {
          unsigned long now = millis();
          if (now - _lastStep >= _cfg.minStepIntervalMs) {
            _lastStep = now;
            _state = STEPPING;
            return true;
          }
        } else {
          drift(reading);
        }
        break;

      case STEPPING:
        // Do not adapt on the impact reading; a hard landing would skew the baseline up.
        _state = PLANTED;
        break;
    }
    recomputeThresholds();
    return false;
  }

  // Forget the baseline and learn it again. Stand still briefly.
  void reset() {
    _state = ADAPTING;
    _sum = 0;
    _count = 0;
    _baseline = 0;
    _planted = _cfg.adcMax;
    _lifted = 0;
    _lastStep = 0;
  }

  State state() const { return _state; }
  const char* stateName() const {
    switch (_state) {
      case ADAPTING: return "ADAPTING";
      case PLANTED: return "PLANTED";
      case LIFTED: return "LIFTED";
      default: return "STEPPING";
    }
  }
  int baseline() const { return (int)_baseline; }
  int plantedThreshold() const { return _planted; }
  int liftedThreshold() const { return _lifted; }
  const char* name() const { return _name; }

  // One line of state for serial debugging. Returns buf.
  char* describe(char* buf, size_t n, int reading) const {
    snprintf(buf, n, "[%-5s] read=%4d state=%-8s base=%4d plant>%4d lift<%4d", _name, reading,
             stateName(), baseline(), _planted, _lifted);
    return buf;
  }

 private:
  void drift(int reading) { _baseline = _baseline * _cfg.decay + (float)reading * (1.0f - _cfg.decay); }

  void recomputeThresholds() {
    _planted = (int)(_baseline * _cfg.plantedPercent / 100.0f);
    _lifted = (int)(_baseline * _cfg.liftedPercent / 100.0f);
    if (_planted > _cfg.adcMax - 5) _planted = _cfg.adcMax - 5;  // keep it reachable
  }

  const char* _name;
  Config _cfg;
  State _state;
  long _sum;
  uint16_t _count;
  float _baseline;
  int _planted;
  int _lifted;
  unsigned long _lastStep;
  std::function<void(int)> _onCalibrated;
};

#endif  // GARY_FOOTSTEP_H
