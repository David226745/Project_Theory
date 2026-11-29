package com.receiptscanner.exception;

/**
 * Root of the application's checked exception hierarchy. Every recoverable
 * failure (bad input, OCR failure, network error...) extends this class so
 * the CLI can catch them in one place and show a friendly message.
 */
public class ReceiptScannerException extends Exception {

    /**
     * Creates an exception with a message.
     *
     * @param message description of the problem
     */
    public ReceiptScannerException(String message) {
        super(message);
    }

    /**
     * Creates an exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public ReceiptScannerException(String message, Throwable cause) {
        super(message, cause);
    }
}
