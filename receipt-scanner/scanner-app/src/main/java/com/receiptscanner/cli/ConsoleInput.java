package com.receiptscanner.cli;

import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.util.AmountParser;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.PrintStream;
import java.math.BigDecimal;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.time.LocalDate;
import java.time.format.DateTimeParseException;
import java.util.Arrays;
import java.util.Optional;

/**
 * Validated console input. Every reader method repeats the question until the
 * answer is valid, and methods that take a current value keep it when the
 * user just presses Enter.
 */
public class ConsoleInput {

    private final BufferedReader in;
    private final PrintStream out;

    /**
     * Creates the input helper.
     *
     * @param in  input stream (usually {@code System.in})
     * @param out output stream for prompts
     */
    public ConsoleInput(InputStream in, PrintStream out) {
        this.in = new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8));
        this.out = out;
    }

    /**
     * Reads one raw line.
     *
     * @param prompt text shown before the cursor
     * @return the trimmed line
     * @throws EndOfInputException when the input stream is closed
     */
    public String line(String prompt) {
        out.print(prompt);
        out.flush();
        try {
            String s = in.readLine();
            if (s == null) {
                throw new EndOfInputException();
            }
            return s.trim();
        } catch (IOException e) {
            throw new EndOfInputException();
        }
    }

    /**
     * Reads a non-empty string, or keeps {@code current} on Enter if it is not null.
     *
     * @param prompt  question
     * @param current current value or {@code null}
     * @return the answer
     */
    public String text(String prompt, String current) {
        while (true) {
            String s = line(withCurrent(prompt, current));
            if (!s.isEmpty()) {
                return s;
            }
            if (current != null) {
                return current;
            }
            out.println("  A value is required.");
        }
    }

    /**
     * Reads an integer within bounds.
     *
     * @param prompt question
     * @param min    lowest allowed value
     * @param max    highest allowed value
     * @param current value kept on Enter, or {@code null} to require an answer
     * @return the number
     */
    public int integer(String prompt, int min, int max, Integer current) {
        while (true) {
            String s = line(withCurrent(prompt, current));
            if (s.isEmpty() && current != null) {
                return current;
            }
            try {
                int v = Integer.parseInt(s);
                if (v >= min && v <= max) {
                    return v;
                }
            } catch (NumberFormatException ignored) {
                // fall through to the message
            }
            out.printf("  Please enter a whole number between %d and %d.%n", min, max);
        }
    }

    /**
     * Reads a non-negative amount, accepting formats like 1,234.50 or 1.234,50.
     *
     * @param prompt  question
     * @param current value kept on Enter, or {@code null}
     * @return the amount
     */
    public BigDecimal amount(String prompt, BigDecimal current) {
        while (true) {
            String s = line(withCurrent(prompt, current == null ? null : current.toPlainString()));
            if (s.isEmpty() && current != null) {
                return current;
            }
            Optional<BigDecimal> v = AmountParser.parse(s);
            if (v.isPresent() && v.get().signum() >= 0) {
                return v.get();
            }
            out.println("  Please enter a non-negative amount, e.g. 12.50");
        }
    }

    /**
     * Reads a date in yyyy-MM-dd format that is not in the future.
     *
     * @param prompt  question
     * @param current value kept on Enter, or {@code null}
     * @return the date
     */
    public LocalDate date(String prompt, LocalDate current) {
        while (true) {
            String s = line(withCurrent(prompt + " (yyyy-MM-dd)", current));
            if (s.isEmpty() && current != null) {
                return current;
            }
            try {
                LocalDate d = LocalDate.parse(s);
                if (!d.isAfter(LocalDate.now())) {
                    return d;
                }
                out.println("  The date cannot be in the future.");
            } catch (DateTimeParseException e) {
                out.println("  Invalid date. Example: 2025-03-14");
            }
        }
    }

    /**
     * Reads a currency code or symbol.
     *
     * @param prompt  question
     * @param current value kept on Enter, or {@code null}
     * @return the currency
     */
    public CurrencyCode currency(String prompt, CurrencyCode current) {
        while (true) {
            String s = line(withCurrent(prompt + " " + Arrays.toString(CurrencyCode.values()), current));
            if (s.isEmpty() && current != null) {
                return current;
            }
            Optional<CurrencyCode> c = CurrencyCode.fromText(s);
            if (c.isPresent()) {
                return c.get();
            }
            out.println("  Unknown currency: " + s);
        }
    }

    /**
     * Reads a yes/no answer.
     *
     * @param prompt question
     * @param def    answer used on Enter
     * @return {@code true} for yes
     */
    public boolean yesNo(String prompt, boolean def) {
        while (true) {
            String s = line(prompt + (def ? " [Y/n]: " : " [y/N]: ")).toLowerCase();
            if (s.isEmpty()) {
                return def;
            }
            if (s.equals("y") || s.equals("yes")) {
                return true;
            }
            if (s.equals("n") || s.equals("no")) {
                return false;
            }
            out.println("  Please answer y or n.");
        }
    }

    /**
     * Reads a file path; surrounding quotes (from drag-and-drop) are removed.
     *
     * @param prompt question
     * @return the path
     */
    public Path path(String prompt) {
        while (true) {
            String s = line(prompt).replaceAll("^\"|\"$", "");
            if (s.isEmpty()) {
                out.println("  A path is required.");
                continue;
            }
            try {
                return Path.of(s);
            } catch (RuntimeException e) {
                out.println("  Invalid path: " + e.getMessage());
            }
        }
    }

    private static String withCurrent(String prompt, Object current) {
        return current == null ? prompt + ": " : prompt + " [" + current + "]: ";
    }

    /** Thrown when standard input is closed (Ctrl+Z / Ctrl+D), so the app can exit cleanly. */
    public static class EndOfInputException extends RuntimeException {
        /** Creates the exception. */
        public EndOfInputException() {
            super("End of input");
        }
    }
}
