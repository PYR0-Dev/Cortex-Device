#ifndef SIMPLE_CLOCK_H
#define SIMPLE_CLOCK_H

#include <Arduino.h>

// A small, header-only clock for Arduino projects.
//
// This clock does not use extra hardware. It keeps time while the Arduino is
// powered by measuring elapsed milliseconds with millis(). By default it
// starts at the time the sketch was compiled.
//
// Important limitation: the clock cannot know how much time passed while the
// Arduino was powered off. It resets to its configured start time after reboot.
class SimpleClock {
 public:
  struct Time {
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
  };

  SimpleClock()
      : startMillis_(0), startSeconds_(0), started_(false) {}

  // Start from the sketch compile time supplied by the Arduino build system.
  void begin() {
    setTimeFromBuild();
  }

  // Read the current time. The returned time wraps after 23:59:59.
  Time now() const {
    if (!started_) {
      return {0, 0, 0};
    }

    const unsigned long elapsedSeconds =
        (unsigned long)(millis() - startMillis_) / 1000UL;
    const unsigned long currentSeconds =
        (startSeconds_ + elapsedSeconds) % SECONDS_PER_DAY;

    return {
        (uint8_t)(currentSeconds / 3600UL),
        (uint8_t)((currentSeconds % 3600UL) / 60UL),
        (uint8_t)(currentSeconds % 60UL)
    };
  }

  // Write the current time as "HH:MM AM" into the supplied character array.
  // The buffer must have room for at least 9 characters including NUL.
  void format(char* buffer, size_t bufferSize) const {
    if (buffer == nullptr || bufferSize == 0) return;

    Time current = now();
    uint8_t displayHour = current.hour % 12;
    if (displayHour == 0) displayHour = 12;
    const char* period = current.hour < 12 ? "AM" : "PM";

    snprintf(
        buffer,
        bufferSize,
        "%02u:%02u %s",
        (unsigned)displayHour,
        (unsigned)current.minute,
        period);
  }

  bool isStarted() const {
    return started_;
  }

 private:
  static const unsigned long SECONDS_PER_DAY = 86400UL;

  unsigned long startMillis_;
  unsigned long startSeconds_;
  bool started_;

  void setTimeFromBuild() {
    const uint8_t hour =
        (uint8_t)((__TIME__[0] - '0') * 10 + (__TIME__[1] - '0'));
    const uint8_t minute =
        (uint8_t)((__TIME__[3] - '0') * 10 + (__TIME__[4] - '0'));
    const uint8_t second =
        (uint8_t)((__TIME__[6] - '0') * 10 + (__TIME__[7] - '0'));

    startSeconds_ = (unsigned long)hour * 3600UL +
                    (unsigned long)minute * 60UL +
                    second;
    startMillis_ = millis();
    started_ = true;
  }
};

#endif
