// newinc/src/proto.h
// Text protocol front-end: tokenizes one command line into (verb, argv) and
// dispatches to a registered verb handler. All verbs (including get/set/caps)
// are registered via protoRegisterVerb; proto.cpp itself has no knowledge of
// params/telemetry/events. Host-testable with a capturing emit callback.
#pragma once

#define PROTO_MAX_ARGV 8
#define PROTO_LINE_MAX 96
#define FW_VERSION "1.0"

typedef void (*ProtoEmit)(const char *line);
typedef void (*ProtoHandler)(int argc, char **argv, ProtoEmit emit);

void protoRegisterVerb(const char *verb, ProtoHandler h);
int  protoTokenize(char *line, char **argv, int maxArgv);   // returns argc
void protoLine(char *line, ProtoEmit emit);                 // dispatch one line (mutated in place)
void protoFeed(char c, ProtoEmit emit);                     // assemble \n-terminated lines
