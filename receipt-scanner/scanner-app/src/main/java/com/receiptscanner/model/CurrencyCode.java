package com.receiptscanner.model;

import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.Locale;
import java.util.Optional;

/**
 * Currencies the application understands, together with the textual markers
 * (symbols, abbreviations, words) that identify them on a receipt.
 */
public enum CurrencyCode {
    USD("US Dollar", "$", "US$", "USD", "DOLLAR", "DOLLARS"),
    EUR("Euro", "€", "EUR", "EURO", "EUROS"),
    LBP("Lebanese Pound", "L.L.", "L.L", "LL", "LBP", "ل.ل", "LIRA"),
    GBP("British Pound", "£", "GBP"),
    CHF("Swiss Franc", "CHF"),
    CAD("Canadian Dollar", "C$", "CAD"),
    JPY("Japanese Yen", "¥", "JPY");

    private final String displayName;
    private final List<String> markers;

    CurrencyCode(String displayName, String... markers) {
        this.displayName = displayName;
        this.markers = List.of(markers);
    }

    /**
     * Returns the human-readable currency name.
     *
     * @return display name, e.g. "Euro"
     */
    public String getDisplayName() {
        return displayName;
    }

    /**
     * Returns the textual markers that indicate this currency on a receipt.
     *
     * @return an unmodifiable list of markers
     */
    public List<String> getMarkers() {
        return Collections.unmodifiableList(markers);
    }

    /**
     * Resolves a currency from an ISO code or any known marker, ignoring case.
     *
     * @param text a code such as "eur", or a marker such as "L.L."
     * @return the matching currency, or empty if none matches
     */
    public static Optional<CurrencyCode> fromText(String text) {
        if (text == null || text.isBlank()) {
            return Optional.empty();
        }
        String t = text.trim().toUpperCase(Locale.ROOT);
        return Arrays.stream(values())
                .filter(c -> c.name().equals(t) || c.markers.stream().anyMatch(m -> m.equalsIgnoreCase(t)))
                .findFirst();
    }

    @Override
    public String toString() {
        return name();
    }
}
