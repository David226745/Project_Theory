package com.receiptscanner.exception;

/**
 * Thrown when user input or a domain object fails validation.
 */
public class ValidationException extends ReceiptScannerException {

    /**
     * Creates the exception with a message.
     *
     * @param message description of the problem
     */
    public ValidationException(String message) {
        super(message);
    }

    /**
     * Creates the exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public ValidationException(String message, Throwable cause) {
        super(message, cause);
    }
}
