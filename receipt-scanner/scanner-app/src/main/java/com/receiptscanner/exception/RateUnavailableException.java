package com.receiptscanner.exception;

/**
 * Thrown when no exchange rate can be obtained for a currency pair and date.
 */
public class RateUnavailableException extends ReceiptScannerException {

    /**
     * Creates the exception with a message.
     *
     * @param message description of the problem
     */
    public RateUnavailableException(String message) {
        super(message);
    }

    /**
     * Creates the exception with a message and cause.
     *
     * @param message description of the problem
     * @param cause   underlying exception
     */
    public RateUnavailableException(String message, Throwable cause) {
        super(message, cause);
    }
}
