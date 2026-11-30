bool otaOutputsInhibited = false;
bool otaFansStopped = false;

namespace founderOutputs {
void inhibit() { otaOutputsInhibited = true; }
}
void fan_forceOff() { otaFansStopped = true; }
