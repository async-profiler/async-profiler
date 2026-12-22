/*
 * Copyright The async-profiler authors
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _SANITIZER_H
#define _SANITIZER_H

#include <stddef.h>

// Removes potentially sensitive data (user content or personal data) from free-form strings
class Sanitizer {
  private:
    static bool isDigit(char c) {
        return c >= '0' && c <= '9';
    }

    static bool isHexDigit(char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    }

    static bool isAlpha(char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    }

    static bool matches(const char* s, const char* pattern);

  public:
    static bool isSafeProperty(const char* key);
    static bool isSafeValue(const char* value);

    // How many leading characters of a JVM argument are safe to keep
    static size_t jvmArg(const char* arg);
    static size_t jvmFlag(const char* flag);

    // Keeps the name of the main class or the JAR file; drops application arguments
    static size_t javaCommand(const char* command);

    // Keeps well-known thread names, truncates others to the first word
    static const char* threadName(const char* name, char* buf, size_t size);
};

#endif // _SANITIZER_H
