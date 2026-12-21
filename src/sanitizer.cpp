/*
 * Copyright The async-profiler authors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "sanitizer.h"

// Values that cannot carry user content
static const char* const SAFE_VALUES[] = {"", "true", "false", "on", "off", "yes", "no"};

// Names of the threads created by the JVM, the JDK or the profiler
static const char* const KNOWN_THREAD_NAMES[] = {
    "Thread-%",
    "Timer-%",
    "pool-%-thread-%",
    "ForkJoinPool-%-worker-%",
    "ForkJoinPool.commonPool-worker-%",
    "VirtualThread-unparker",
    "Read-Poller",
    "Write-Poller",
    "process reaper",
    "Keep-Alive-Timer",
    "HttpClient-%-Worker-%",
    "HttpClient-%-SelectorManager",
    "Reference Handler",
    "Common-Cleaner",
    "Signal Dispatcher",
    "Service Thread",
    "Notification Thread",
    "Monitor Deflation Thread",
    "Attach Listener",
    "C% CompilerThread%",
    "JVMCI CompilerThread%",
    "JFR Recorder Thread",
    "JFR Periodic Tasks",
    "JFR Recording Scheduler",
    "Async-profiler Sampler",
    "Async-profiler Timer"
};

// Matches the entire string against a pattern, where '%' stands for one or more digits
bool Sanitizer::matches(const char* s, const char* pattern) {
    for (; *pattern; pattern++) {
        if (*pattern == '%') {
            if (!isDigit(*s)) return false;
            while (isDigit(*s)) s++;
        } else if (*s++ != *pattern) {
            return false;
        }
    }
    return *s == 0;
}

bool Sanitizer::isSafeProperty(const char* key) {
    return strncmp(key, "java.vm.", 8) == 0
        || strcmp(key, "jdk.debug") == 0
        || strcmp(key, "sun.java.launcher") == 0;
}

// A value is safe, if it is either empty, an on/off switch, or a number with an optional unit
bool Sanitizer::isSafeValue(const char* value) {
    for (int i = 0; i < sizeof(SAFE_VALUES) / sizeof(SAFE_VALUES[0]); i++) {
        if (strcasecmp(value, SAFE_VALUES[i]) == 0) {
            return true;
        }
    }

    const char* p = value;
    if (*p == '-' || *p == '+') p++;
    if (!isDigit(*p)) {
        return false;
    }

    // Hex number
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
        while (isHexDigit(*p)) p++;
        return *p == 0;
    }

    // Decimal number
    while (isDigit(*p)) p++;
    if (*p == '.') {
        p++;
        while (isDigit(*p)) p++;
    }

    // Units like 512m, 75%
    if (isAlpha(*p) || *p == '%') p++;
    return *p == 0;
}

// Returns the number of leading characters of a JVM argument that are safe to keep
size_t Sanitizer::jvmArg(const char* arg) {
    if (strncmp(arg, "-XX:", 4) == 0) {
        return 4 + jvmFlag(arg + 4);
    } else if (strncmp(arg, "-X", 2) == 0) {
        // -X options with a colon typically take a path or other string
        return strchr(arg, ':') == nullptr ? strlen(arg) : 0;
    } else if (strncmp(arg, "--add-", 6) == 0) {
        // --add-opens, --add-exports, --add-modules, --add-reads
        return strlen(arg);
    }
    return 0;
}

// Sanitizes a JVM flag without -XX: prefix, like +UseG1GC or MaxHeapSize=2g
size_t Sanitizer::jvmFlag(const char* flag) {
    if (flag[0] == '+' || flag[0] == '-') {
        return strlen(flag);  // boolean flag
    }

    const char* value = strchr(flag, '=');
    if (value == nullptr) {
        return strlen(flag);  // no value given
    }

    // For unsafe flags, keep the flag name only
    return isSafeValue(value + 1) ? strlen(flag) : value - flag;
}

size_t Sanitizer::javaCommand(const char* command) {
    return std::min(strcspn(command, " "), (size_t)1024);
}

const char* Sanitizer::threadName(const char* name, char* buf, size_t size) {
    for (int i = 0; i < sizeof(KNOWN_THREAD_NAMES) / sizeof(KNOWN_THREAD_NAMES[0]); i++) {
        if (matches(name, KNOWN_THREAD_NAMES[i])) {
            return name;
        }
    }

    for (const char* p = name; *p; p++) {
        if (!isAlpha(*p)) {
            snprintf(buf, size, "%.*s*", (int)(p - name), name);
            return buf;
        }
    }

    return name;
}
