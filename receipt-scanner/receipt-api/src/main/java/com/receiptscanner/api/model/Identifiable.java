package com.receiptscanner.api.model;

/**
 * A MongoDB document with a string id, so that generic CRUD code can work
 * on any resource.
 */
public interface Identifiable {

    /**
     * Returns the document id.
     *
     * @return id, {@code null} before insertion
     */
    String getId();

    /**
     * Sets the document id.
     *
     * @param id the id
     */
    void setId(String id);
}
