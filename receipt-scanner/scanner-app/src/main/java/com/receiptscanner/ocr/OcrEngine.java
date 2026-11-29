package com.receiptscanner.ocr;

import com.receiptscanner.exception.OcrException;

import java.nio.file.Path;

/**
 * Extracts raw text from a receipt file.
 */
public interface OcrEngine {

    /**
     * Returns a short name for menus and logs.
     *
     * @return engine name
     */
    String getName();

    /**
     * Tells whether this engine can read the given file (usually by extension).
     *
     * @param file file to check
     * @return {@code true} if supported
     */
    boolean supports(Path file);

    /**
     * Extracts the text of the receipt.
     *
     * @param file receipt file
     * @return the recognized text
     * @throws OcrException if the file is missing, unreadable or recognition fails
     */
    String extractText(Path file) throws OcrException;
}
