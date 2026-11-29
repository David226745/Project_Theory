package com.receiptscanner.exception;

/**
 * Thrown when expenses cannot be exported to, or loaded from, a file.
 */
public class ExportException extends ReceiptScannerException {

    /**
     * Creates the exception with a message.
     *
     * @param message description of the problem
     */
    public ExportException(String message) {
        super(message);
    }

    /**
     * Creates the exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public ExportException(String message, Throwable cause) {
        super(message, cause);
    }
}
