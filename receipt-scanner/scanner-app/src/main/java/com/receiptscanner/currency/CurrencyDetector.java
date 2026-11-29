package com.receiptscanner.currency;

import com.receiptscanner.model.CurrencyCode;

import java.util.EnumMap;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Optional;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Detects the currency of a receipt from its text by counting currency
 * markers ($, €, L.L., LBP, USD, EUR...). ISO codes weigh more than symbols,
 * because a symbol like "$" is shared by several currencies.
 */
public class CurrencyDetector {

    private static final int ISO_CODE_WEIGHT = 3;
    private static final int MARKER_WEIGHT = 1;

    private final Map<CurrencyCode, Map<Pattern, Integer>> patterns = new EnumMap<>(CurrencyCode.class);

    /** Builds the marker patterns for every known currency. */
    public CurrencyDetector() {
        for (CurrencyCode code : CurrencyCode.values()) {
            Map<Pattern, Integer> forCode = new LinkedHashMap<>();
            for (String marker : code.getMarkers()) {
                forCode.put(toPattern(marker), marker.equalsIgnoreCase(code.name()) ? ISO_CODE_WEIGHT : MARKER_WEIGHT);
            }
            patterns.put(code, forCode);
        }
    }

    private static Pattern toPattern(String marker) {
        boolean wordLike = marker.chars().allMatch(Character::isLetter);
        String quoted = Pattern.quote(marker);
        if (wordLike) {
            // Avoid matching LL inside SHELL or EUR inside EUROPE.
            return Pattern.compile("(?<!\\p{L})" + quoted + "(?!\\p{L})", Pattern.CASE_INSENSITIVE);
        }
        return Pattern.compile(quoted, Pattern.CASE_INSENSITIVE);
    }

    /**
     * Detects the most likely currency in the text.
     *
     * @param text receipt text
     * @return the best-scoring currency, or empty if no marker was found
     */
    public Optional<CurrencyCode> detect(String text) {
        if (text == null || text.isBlank()) {
            return Optional.empty();
        }
        CurrencyCode best = null;
        int bestScore = 0;
        for (Map.Entry<CurrencyCode, Map<Pattern, Integer>> e : patterns.entrySet()) {
            int score = 0;
            for (Map.Entry<Pattern, Integer> p : e.getValue().entrySet()) {
                Matcher m = p.getKey().matcher(text);
                while (m.find()) {
                    score += p.getValue();
                }
            }
            if (score > bestScore) {
                bestScore = score;
                best = e.getKey();
            }
        }
        return Optional.ofNullable(best);
    }
}
