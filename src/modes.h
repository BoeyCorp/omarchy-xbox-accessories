#pragma once

// The binary has three modes, picked by the first argument in main.cpp.
int runGui(int argc, char *argv[]);     // "open", or no argument
int runDaemon(int argc, char *argv[]);  // "daemon"
int runCli(int argc, char *argv[]);     // anything else: status, profile, skill
