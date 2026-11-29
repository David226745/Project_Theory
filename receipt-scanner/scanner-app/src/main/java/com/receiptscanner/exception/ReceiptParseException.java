package com.receiptscanner.exception;

/**
 * Thrown when OCR text cannot be parsed into a receipt.
 */
public class ReceiptParseException extends ReceiptScannerException {

    /**
     * Creates the exception with a message.
     *
     * @param message description of the problem
     */
    public ReceiptParseException(String message) {
        super(message);
    }

    /**
     * Creates the exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public ReceiptParseException(String message, Throwable cause) {
        super(message, cause);
    }
}
