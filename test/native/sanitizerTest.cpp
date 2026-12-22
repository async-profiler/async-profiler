/*
 * Copyright The async-profiler authors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "testRunner.hpp"
#include "sanitizer.h"

#define CHECK_STR(expr, expected)      \
    {                                  \
        std::string s = expr;          \
        CHECK_EQ(s.c_str(), expected); \
    }

#define CHECK_THREAD(name, expected)                                      \
    {                                                                     \
        char buf[64];                                                     \
        const char* s = Sanitizer::threadName(name, buf, sizeof(buf));    \
        CHECK_EQ(s, expected);                                            \
    }

// Checks which part of a JVM argument or a command survives sanitization
#define CHECK_ARG(arg, expected) CHECK_STR(std::string(arg, Sanitizer::jvmArg(arg)), expected)
#define CHECK_FLAG(flag, expected) CHECK_STR(std::string(flag, Sanitizer::jvmFlag(flag)), expected)
#define CHECK_COMMAND(command, expected) CHECK_STR(std::string(command, Sanitizer::javaCommand(command)), expected)

TEST_CASE(Sanitizer_known_thread_names) {
    CHECK_THREAD("Reference Handler", "Reference Handler");
    CHECK_THREAD("Signal Dispatcher", "Signal Dispatcher");
    CHECK_THREAD("C2 CompilerThread0", "C2 CompilerThread0");
    CHECK_THREAD("Thread-5", "Thread-5");
    CHECK_THREAD("pool-1-thread-23", "pool-1-thread-23");
    CHECK_THREAD("ForkJoinPool-2-worker-11", "ForkJoinPool-2-worker-11");
    CHECK_THREAD("ForkJoinPool.commonPool-worker-3", "ForkJoinPool.commonPool-worker-3");
    CHECK_THREAD("HttpClient-1-SelectorManager", "HttpClient-1-SelectorManager");
}

TEST_CASE(Sanitizer_alphabetic_thread_names) {
    // A name that consists of a single word is kept
    CHECK_THREAD("main", "main");
    CHECK_THREAD("Finalizer", "Finalizer");
    CHECK_THREAD("DestroyJavaVM", "DestroyJavaVM");
    CHECK_THREAD("", "");
}

TEST_CASE(Sanitizer_truncated_thread_names) {
    // Other names are cut at the first non-letter
    CHECK_THREAD("http-nio-8080-exec-12", "http*");
    CHECK_THREAD("qtp1234567-45", "qtp*");
    CHECK_THREAD("request-8f3a2b1c", "request*");
    CHECK_THREAD("HikariPool-1 housekeeper", "HikariPool*");
    CHECK_THREAD("OkHttp https://api.example.com/users/42", "OkHttp*");
    CHECK_THREAD("RMI TCP Connection(2)-192.168.1.5", "RMI*");
    CHECK_THREAD("kafka-coordinator-heartbeat-thread | orders-group", "kafka*");
    CHECK_THREAD("john.doe@example.com", "john*");
    CHECK_THREAD("user=alice", "user*");
    CHECK_THREAD("12345", "*");
    CHECK_THREAD("[tid=1234]", "*");

    // Almost a known name
    CHECK_THREAD("pool-1-thread-", "pool*");
    CHECK_THREAD("pool-1-thread-2 alice", "pool*");
    CHECK_THREAD("Thread-alice", "Thread*");
}

TEST_CASE(Sanitizer_long_thread_name) {
    char buf[8];
    CHECK_EQ(Sanitizer::threadName("abcdefghijklmnop-1", buf, sizeof(buf)), "abcdefg");
}

TEST_CASE(Sanitizer_jvm_args) {
    // -X options without a colon are kept
    CHECK_ARG("-Xmx4g", "-Xmx4g");
    CHECK_ARG("-Xss512k", "-Xss512k");
    CHECK_ARG("-Xint", "-Xint");
    CHECK_ARG("-Xlog:gc*:file=/var/log/gc.log", "");
    CHECK_ARG("-Xbootclasspath/a:/home/alice/lib.jar", "");

    // Module system options are kept
    CHECK_ARG("--add-opens=java.base/java.lang=ALL-UNNAMED", "--add-opens=java.base/java.lang=ALL-UNNAMED");
    CHECK_ARG("--add-exports=java.base/sun.nio.ch=ALL-UNNAMED", "--add-exports=java.base/sun.nio.ch=ALL-UNNAMED");
    CHECK_ARG("--add-modules=jdk.incubator.vector", "--add-modules=jdk.incubator.vector");

    // Everything else is dropped, including system properties
    CHECK_ARG("-Dapp.debug=true", "");
    CHECK_ARG("-Dapp.port=8080", "");
    CHECK_ARG("-Duser.fullname=John Smith", "");
    CHECK_ARG("-Dflag", "");
    CHECK_ARG("-javaagent:/home/alice/agent.jar=apikey=123", "");
    CHECK_ARG("-agentlib:jdwp=transport=dt_socket", "");
    CHECK_ARG("--module-path=/home/alice/mods", "");
    CHECK_ARG("--enable-preview", "");
    CHECK_ARG("-verbose:gc", "");
    CHECK_ARG("-ea", "");
    CHECK_ARG("alice", "");
    CHECK_ARG("", "");
}

TEST_CASE(Sanitizer_jvm_flags) {
    // Boolean flags
    CHECK_ARG("-XX:+UseG1GC", "-XX:+UseG1GC");
    CHECK_ARG("-XX:-UseCompressedOops", "-XX:-UseCompressedOops");
    CHECK_FLAG("+UseG1GC", "+UseG1GC");
    CHECK_FLAG("-UseCompressedOops", "-UseCompressedOops");
    CHECK_FLAG("PrintFlagsFinal", "PrintFlagsFinal");

    // Numeric and boolean values are kept
    CHECK_ARG("-XX:MaxGCPauseMillis=200", "-XX:MaxGCPauseMillis=200");
    CHECK_ARG("-XX:MaxRAMPercentage=75.5", "-XX:MaxRAMPercentage=75.5");
    CHECK_ARG("-XX:ReservedCodeCacheSize=240m", "-XX:ReservedCodeCacheSize=240m");
    CHECK_ARG("-XX:HeapBaseMinAddress=0x800000000", "-XX:HeapBaseMinAddress=0x800000000");
    CHECK_ARG("-XX:UseG1GC=true", "-XX:UseG1GC=true");
    CHECK_FLAG("MaxHeapSize=2g", "MaxHeapSize=2g");

    // Other values belong to string flags: only the name is kept
    CHECK_ARG("-XX:NativeMemoryTracking=summary", "-XX:NativeMemoryTracking");
    CHECK_ARG("-XX:HeapDumpPath=0xdump", "-XX:HeapDumpPath");
    CHECK_ARG("-XX:ErrorFile=/home/alice/hs_err.log", "-XX:ErrorFile");
    CHECK_ARG("-XX:OnOutOfMemoryError=kill -9 %p", "-XX:OnOutOfMemoryError");
    CHECK_ARG("-XX:Flags=/home/alice/.hotspotrc", "-XX:Flags");
    CHECK_FLAG("OnError=gdb -p %p", "OnError");
}

TEST_CASE(Sanitizer_safe_values) {
    CHECK_EQ(Sanitizer::isSafeValue(""), true);
    CHECK_EQ(Sanitizer::isSafeValue("true"), true);
    CHECK_EQ(Sanitizer::isSafeValue("OFF"), true);
    CHECK_EQ(Sanitizer::isSafeValue("16"), true);
    CHECK_EQ(Sanitizer::isSafeValue("-0.75"), true);
    CHECK_EQ(Sanitizer::isSafeValue("512m"), true);
    CHECK_EQ(Sanitizer::isSafeValue("75%"), true);
    CHECK_EQ(Sanitizer::isSafeValue("0x1F"), true);

    CHECK_EQ(Sanitizer::isSafeValue("alice"), false);
    CHECK_EQ(Sanitizer::isSafeValue("truth"), false);
    CHECK_EQ(Sanitizer::isSafeValue("-"), false);
    CHECK_EQ(Sanitizer::isSafeValue("k"), false);
    CHECK_EQ(Sanitizer::isSafeValue("100ms"), false);
    CHECK_EQ(Sanitizer::isSafeValue("1.2.3"), false);
    CHECK_EQ(Sanitizer::isSafeValue("12ab34"), false);
    CHECK_EQ(Sanitizer::isSafeValue("10.0.0.1"), false);
    CHECK_EQ(Sanitizer::isSafeValue("0xdump"), false);
    CHECK_EQ(Sanitizer::isSafeValue("42 alice"), false);
}

TEST_CASE(Sanitizer_java_command) {
    // Only the first word is kept: this is either the main class or the JAR file
    CHECK_COMMAND("com.example.Main", "com.example.Main");
    CHECK_COMMAND("com.example.Main$Inner --user alice --password secret", "com.example.Main$Inner");
    CHECK_COMMAND("/opt/app/server.jar --port 8080", "/opt/app/server.jar");
    CHECK_COMMAND("", "");

    std::string long_command(5000, 'a');
    CHECK_EQ(Sanitizer::javaCommand(long_command.c_str()), 1024);
}

TEST_CASE(Sanitizer_system_properties) {
    CHECK_EQ(Sanitizer::isSafeProperty("java.vm.name"), true);
    CHECK_EQ(Sanitizer::isSafeProperty("java.vm.specification.version"), true);
    CHECK_EQ(Sanitizer::isSafeProperty("jdk.debug"), true);
    CHECK_EQ(Sanitizer::isSafeProperty("sun.java.launcher"), true);

    CHECK_EQ(Sanitizer::isSafeProperty("java.vm"), false);
    CHECK_EQ(Sanitizer::isSafeProperty("java.home"), false);
    CHECK_EQ(Sanitizer::isSafeProperty("java.class.path"), false);
    CHECK_EQ(Sanitizer::isSafeProperty("sun.java.command"), false);
    CHECK_EQ(Sanitizer::isSafeProperty("user.name"), false);
    CHECK_EQ(Sanitizer::isSafeProperty("app.enabled"), false);
}
