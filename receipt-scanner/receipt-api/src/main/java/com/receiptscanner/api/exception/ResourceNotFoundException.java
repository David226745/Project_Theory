package com.receiptscanner.api.exception;

/**
 * Thrown when a resource id does not exist; mapped to HTTP 404.
 */
public class ResourceNotFoundException extends RuntimeException {

    /**
     * Creates the exception.
     *
     * @param resource resource name
     * @param id       requested id
     */
    public ResourceNotFoundException(String resource, String id) {
        super(resource + " not found: " + id);
    }
}
