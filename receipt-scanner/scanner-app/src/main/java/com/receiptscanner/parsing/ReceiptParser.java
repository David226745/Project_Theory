package com.receiptscanner.parsing;

import com.receiptscanner.exception.ReceiptParseException;
import com.receiptscanner.model.Receipt;

/**
 * Turns OCR text into a {@link Receipt}. Each implementation understands one
 * receipt layout.
 */
public interface ReceiptParser {

    /**
     * Returns the layout name.
     *
     * @return name shown to the user
     */
    String getName();

    /**
     * Estimates how well this parser fits the text: higher is better, 0 means
     * no item lines were recognized.
     *
     * @param text OCR text
     * @return a non-negative score
     */
    int matchScore(String text);

    /**
     * Parses the text. Fields that cannot be found are left empty so the
     * user can fill them in during review.
     *
     * @param text OCR text
     * @return the extracted receipt
     * @throws ReceiptParseException if the text is empty
     */
    Receipt parse(String text) throws ReceiptParseException;
}
