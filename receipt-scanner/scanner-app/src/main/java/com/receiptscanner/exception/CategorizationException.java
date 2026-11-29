package com.receiptscanner.exception;

/**
 * Thrown when category rules cannot be read or saved.
 */
public class CategorizationException extends ReceiptScannerException {

    /**
     * Creates the exception with a message.
     *
     * @param message description of the problem
     */
    public CategorizationException(String message) {
        super(message);
    }

    /**
     * Creates the exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public CategorizationException(String message, Throwable cause) {
        super(message, cause);
    }
}
