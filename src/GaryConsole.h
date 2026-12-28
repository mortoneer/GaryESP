#ifndef GARY_CONSOLE_H
#define GARY_CONSOLE_H

// GaryConsole: Mermaid Man's console. Type a command on the serial monitor, something happens.
// Generalized from audio-trigger ("recalibrate") and audio-listener-serial ("RELAY|MAC|payload").
//
//   GaryConsole console;
//   console.on("recalibrate", "learn the sensor baseline again", [](const std::string& args) { ... });
//   console.on("led", "led on|off", [](const std::string& args) { ... });
//   void loop() { console.loop(); }          // reads Serial
//
// A line is "command" or "command args" or "command|args". The command is case-insensitive.
// "help" is built in and lists every registered command.
//
// handleLine() takes a plain string, so it can be tested without a serial port.

#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <functional>
#include <string>
#include <vector>
#include "GaryRouter.h"

class GaryConsole {
 public:
  typedef std::function<void(const std::string& args)> Handler;
  typedef std::function<void(const std::string& text)> Printer;

  GaryConsole() : _out(nullptr), _maxLine(256) {
#ifdef ARDUINO
    _stream = nullptr;
#endif
  }

  GaryConsole& on(const char* command, const char* help, const Handler& handler) {
    Cmd c;
    c.name = command;
    c.help = help;
    c.handler = handler;
    _cmds.push_back(c);
    return *this;
  }

  // Where replies go. Defaults to nothing until set; the Arduino overload below uses Serial.
  void setPrinter(const Printer& p) { _out = p; }

  // Returns true if a command matched.
  bool handleLine(const std::string& rawLine) {
    std::string line = trim(rawLine);
    if (line.empty()) return false;

    size_t cut = line.find_first_of(" |");
    std::string name = (cut == std::string::npos) ? line : line.substr(0, cut);
    std::string args = (cut == std::string::npos) ? "" : trim(line.substr(cut + 1));

    for (size_t i = 0; i < _cmds.size(); i++) {
      if (GaryRouter::equalsIgnoreCase(_cmds[i].name, name)) {
        if (_cmds[i].handler) _cmds[i].handler(args);
        return true;
      }
    }
    if (GaryRouter::equalsIgnoreCase(name, "help")) {
      print("Commands:");
      for (size_t i = 0; i < _cmds.size(); i++) print("  " + _cmds[i].name + "  " + _cmds[i].help);
      return true;
    }
    print("Unknown command '" + name + "'. Try 'help'.");
    return false;
  }

  // Feed characters from any source. Calls handleLine() on each newline.
  void feedChar(char c) {
    if (c == '\r') return;
    if (c == '\n') {
      handleLine(_line);
      _line.clear();
    } else if (_line.size() < _maxLine) {
      _line += c;
    }
  }

  size_t commandCount() const { return _cmds.size(); }

#ifdef ARDUINO
  // Read from a Stream (Serial by default). Call every loop().
  void attach(Stream& stream) {
    _stream = &stream;
    if (!_out) _out = [this](const std::string& s) { _stream->println(s.c_str()); };
  }
  void loop() {
    if (!_stream) return;
    while (_stream->available() > 0) feedChar((char)_stream->read());
  }
#endif

 private:
  struct Cmd {
    std::string name;
    std::string help;
    Handler handler;
  };

  void print(const std::string& s) {
    if (_out) _out(s);
  }

  static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
  }

  std::vector<Cmd> _cmds;
  Printer _out;
#ifdef ARDUINO
  Stream* _stream;
#endif
  std::string _line;
  size_t _maxLine;
};

#endif  // GARY_CONSOLE_H
