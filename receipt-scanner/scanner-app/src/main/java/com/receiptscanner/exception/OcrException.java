package com.receiptscanner.exception;

/**
 * Thrown when text cannot be extracted from a receipt image or file.
 */
public class OcrException extends ReceiptScannerException {

    /**
     * Creates the exception with a message.
     *
     * @param message description of the problem
     */
    public OcrException(String message) {
        super(message);
    }

    /**
     * Creates the exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public OcrException(String message, Throwable cause) {
        super(message, cause);
    }
}
