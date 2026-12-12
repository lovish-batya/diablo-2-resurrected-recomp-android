// Runs one external tool: streams its merged output line by line (to a size-capped log and a listener), can be cancelled,
// and stops the tool together with anything it started. Plain Java without Android classes, testable on the host
// (dm/android/tests/ToolProcessTest.java).
package com.lovish.d2rmobile;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Map;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;

final class ToolProcess {
    interface Lines { void line(String line); }

    /** How to stop a tool; the default kills only the process itself. */
    interface Killer { void kill(Process process); }

    static final long LOG_LIMIT = 8L << 20;

    private ToolProcess() { }

    /**
     * Runs the command and returns its exit code. Throws PreparationJob.Cancelled when cancelled() becomes true
     * (after killing the tool); the caller's job then ends as CANCELLED.
     */
    static int run(List<String> command, Map<String, String> environment, File directory, File log, Lines lines,
                   BooleanSupplier cancelled, Killer killer) throws IOException, InterruptedException {
        ProcessBuilder builder = new ProcessBuilder(command);
        builder.environment().putAll(environment);
        builder.directory(directory);
        builder.redirectErrorStream(true);
        Process process = builder.start();
        Thread reader = new Thread(() -> {
            try (BufferedReader in = new BufferedReader(new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8));
                 OutputStream out = log == null ? null : new FileOutputStream(log, true)) {
                long written = 0;
                String line;
                while ((line = in.readLine()) != null) {
                    if (out != null && written < LOG_LIMIT) {
                        byte[] bytes = (line + "\n").getBytes(StandardCharsets.UTF_8);
                        out.write(bytes);
                        written += bytes.length;
                    }
                    try { lines.line(line); } catch (RuntimeException ignored) { }
                }
            } catch (IOException ignored) {
                // the tool's output is diagnostic only; a broken pipe ends reading, the exit code still decides success
            }
        }, "tool-output");
        reader.start();
        try {
            while (!process.waitFor(200, TimeUnit.MILLISECONDS)) {
                if (cancelled.getAsBoolean()) {
                    killer.kill(process);
                    process.waitFor(10, TimeUnit.SECONDS);
                    reader.join(2000);
                    throw new PreparationJob.Cancelled();
                }
            }
        } catch (InterruptedException e) {
            killer.kill(process);
            reader.join(2000);
            throw e;
        }
        reader.join(5000);
        return process.exitValue();
    }
}
