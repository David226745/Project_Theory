package com.receiptscanner.util;

import java.math.BigDecimal;
import java.util.Optional;
import java.util.regex.Pattern;

/**
 * Parses money amounts written in the many formats found on receipts:
 * {@code 1,234.56}, {@code 1.234,56}, {@code 150,000}, {@code 12.5} or
 * {@code 3,50}.
 */
public final class AmountParser {

    /** Matches one amount token inside a line of text. */
    public static final Pattern AMOUNT = Pattern.compile("\\d{1,3}(?:[.,]\\d{3})+(?:[.,]\\d{1,2})?|\\d+(?:[.,]\\d{1,2})?");

    private static final Pattern THOUSANDS_ONLY = Pattern.compile("\\d{1,3}([.,])\\d{3}(\\1\\d{3})*");

    private AmountParser() {
    }

    /**
     * Converts an amount token to a {@link BigDecimal}.
     *
     * @param raw the token, e.g. "1.234,56"
     * @return the parsed value, or empty if the text is not a number
     */
    public static Optional<BigDecimal> parse(String raw) {
        if (raw == null) {
            return Optional.empty();
        }
        String s = raw.trim().replace(" ", "").replace(" ", "");
        if (s.isEmpty()) {
            return Optional.empty();
        }
        int lastDot = s.lastIndexOf('.');
        int lastComma = s.lastIndexOf(',');
        String normalized;
        if (lastDot >= 0 && lastComma >= 0) {
            // Whichever separator comes last is the decimal separator.
            char decimal = lastDot > lastComma ? '.' : ',';
            char group = decimal == '.' ? ',' : '.';
            normalized = s.replace(String.valueOf(group), "").replace(decimal, '.');
        } else if (THOUSANDS_ONLY.matcher(s).matches()) {
            // "150,000" or "1.500.000": separators are grouping only.
            normalized = s.replace(",", "").replace(".", "");
        } else {
            normalized = s.replace(',', '.');
        }
        try {
            return Optional.of(new BigDecimal(normalized));
        } catch (NumberFormatException e) {
            return Optional.empty();
        }
    }
}
