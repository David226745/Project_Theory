package com.receiptscanner.model;

import com.receiptscanner.exception.ValidationException;

/**
 * Implemented by objects that can check their own invariants.
 */
public interface Validatable {

    /**
     * Verifies that the object is in a consistent state.
     *
     * @throws ValidationException describing the first problem found
     */
    void validate() throws ValidationException;
}
