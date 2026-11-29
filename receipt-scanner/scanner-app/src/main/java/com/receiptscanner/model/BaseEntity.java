package com.receiptscanner.model;

import java.util.Objects;
import java.util.UUID;

/**
 * Abstract base for every persistent domain object. Gives each entity a stable
 * unique identifier and identity-based {@code equals}/{@code hashCode}.
 */
public abstract class BaseEntity implements Validatable {

    private String id;

    /** Creates an entity with a freshly generated random id. */
    protected BaseEntity() {
        this.id = UUID.randomUUID().toString();
    }

    /**
     * Returns the unique identifier.
     *
     * @return the id, never {@code null}
     */
    public String getId() {
        return id;
    }

    /**
     * Sets the identifier (used when loading persisted data).
     *
     * @param id the id; blank values are replaced by a new random id
     */
    public void setId(String id) {
        this.id = (id == null || id.isBlank()) ? UUID.randomUUID().toString() : id;
    }

    /**
     * Returns a short, human-friendly version of the id (first 8 characters).
     *
     * @return the short id
     */
    public String shortId() {
        return id.length() > 8 ? id.substring(0, 8) : id;
    }

    @Override
    public boolean equals(Object o) {
        if (this == o) {
            return true;
        }
        if (o == null || getClass() != o.getClass()) {
            return false;
        }
        return Objects.equals(id, ((BaseEntity) o).id);
    }

    @Override
    public int hashCode() {
        return Objects.hash(id);
    }
}
