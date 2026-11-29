package com.receiptscanner.parsing;

import com.receiptscanner.exception.ReceiptParseException;
import com.receiptscanner.model.Receipt;

import java.util.List;

/**
 * Chooses the {@link ReceiptParser} whose layout best fits a text and runs it.
 */
public class ParserSelector {

    private final List<ReceiptParser> parsers;

    /**
     * Creates the selector.
     *
     * @param parsers available parsers; the first one wins ties
     * @throws IllegalArgumentException if the list is empty
     */
    public ParserSelector(List<ReceiptParser> parsers) {
        if (parsers == null || parsers.isEmpty()) {
            throw new IllegalArgumentException("At least one parser is required");
        }
        this.parsers = List.copyOf(parsers);
    }

    /**
     * Returns the best parser for the text.
     *
     * @param text OCR text
     * @return the highest-scoring parser
     */
    public ReceiptParser select(String text) {
        ReceiptParser best = parsers.get(0);
        int bestScore = best.matchScore(text);
        for (ReceiptParser p : parsers.subList(1, parsers.size())) {
            int score = p.matchScore(text);
            if (score > bestScore) {
                best = p;
                bestScore = score;
            }
        }
        return best;
    }

    /**
     * Selects a parser and parses the text.
     *
     * @param text OCR text
     * @return the parsed receipt
     * @throws ReceiptParseException if the text is empty
     */
    public Receipt parse(String text) throws ReceiptParseException {
        return select(text).parse(text);
    }

    /**
     * Returns the registered parsers.
     *
     * @return parsers in priority order
     */
    public List<ReceiptParser> getParsers() {
        return parsers;
    }
}
