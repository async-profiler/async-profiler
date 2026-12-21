/*
 * Copyright The async-profiler authors
 * SPDX-License-Identifier: Apache-2.0
 */

package test.jfr;

public class SensitiveData {
    private static volatile long value;

    private static void burnCpu() {
        while (true) {
            value += System.nanoTime() % 7;
        }
    }

    public static void main(String[] args) throws Exception {
        new Thread(SensitiveData::burnCpu, "request-42 https://example.com/users/alice").start();
        new Thread(SensitiveData::burnCpu, "pool-1-thread-2").start();
        burnCpu();
    }
}
