// newinc/src/proto.cpp
// Text line protocol dispatcher. Pure line-framework: assembles characters into
// lines (protoFeed), tokenizes (protoTokenize), and dispatches to a verb table
// (protoRegisterVerb). Does NOT include params/telemetry/events — those layers
// register their handlers from outside (cmd.cpp for device; test stubs for host
// tests). Host-testable with a capturing emit callback.
#include "proto.h"
#include <string.h>
#include <stdint.h>

#define PROTO_MAX_VERBS 20

static struct { const char *verb; ProtoHandler h; } g_verbs[PROTO_MAX_VERBS];
static int g_verbN = 0;

void protoRegisterVerb(const char *verb, ProtoHandler h) {
    if (g_verbN < PROTO_MAX_VERBS) {
        g_verbs[g_verbN].verb = verb;
        g_verbs[g_verbN].h   = h;
        g_verbN++;
    }
}

int protoTokenize(char *line, char **argv, int maxArgv) {
    int argc = 0;
    char *p = line;
    while (*p && argc < maxArgv) {
        while (*p == ' ' || *p == '\t') *p++ = '\0';
        if (!*p) break;
        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t') p++;
    }
    return argc;
}

void protoLine(char *line, ProtoEmit emit) {
    char *argv[PROTO_MAX_ARGV];
    int argc = protoTokenize(line, argv, PROTO_MAX_ARGV);
    if (argc == 0) return;
    for (int i = 0; i < g_verbN; i++) {
        if (strcmp(argv[0], g_verbs[i].verb) == 0) {
            g_verbs[i].h(argc, argv, emit);
            return;
        }
    }
    // unknown verb
    char out[80];
    char *b = out;
    const char *s;
    for (s = "err unknown verb="; *s; ) *b++ = *s++;
    for (s = argv[0]; *s; ) *b++ = *s++;
    *b = '\0';
    emit(out);
}

void protoFeed(char c, ProtoEmit emit) {
    static char buf[PROTO_LINE_MAX];
    static int n = 0;
    if (c == '\n' || c == '\r') {
        if (n > 0) { buf[n] = '\0'; protoLine(buf, emit); n = 0; }
        return;
    }
    if (n < PROTO_LINE_MAX - 1) buf[n++] = c;
    else n = 0;   // overlong line: drop and resync
}
