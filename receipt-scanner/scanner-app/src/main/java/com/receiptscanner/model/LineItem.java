package com.receiptscanner.model;

import com.fasterxml.jackson.annotation.JsonIgnore;
import com.receiptscanner.exception.ValidationException;

import java.math.BigDecimal;
import java.math.RoundingMode;

/**
 * One purchased line on a receipt: a product name, a quantity and a unit price.
 */
public class LineItem implements Validatable {

    private String name;
    private int quantity = 1;
    private BigDecimal unitPrice = BigDecimal.ZERO;
    private String category;

    /** No-arg constructor required by Jackson and OpenCSV. */
    public LineItem() {
    }

    /**
     * Creates a line item.
     *
     * @param name      product name
     * @param quantity  number of units (must be positive)
     * @param unitPrice price of one unit (must not be negative)
     */
    public LineItem(String name, int quantity, BigDecimal unitPrice) {
        this.name = name;
        this.quantity = quantity;
        this.unitPrice = unitPrice;
    }

    /**
     * Returns the product name.
     *
     * @return product name
     */
    public String getName() {
        return name;
    }

    /**
     * Sets the product name.
     *
     * @param name product name
     */
    public void setName(String name) {
        this.name = name == null ? null : name.trim();
    }

    /**
     * Returns the quantity.
     *
     * @return quantity
     */
    public int getQuantity() {
        return quantity;
    }

    /**
     * Sets the quantity.
     *
     * @param quantity number of units
     */
    public void setQuantity(int quantity) {
        this.quantity = quantity;
    }

    /**
     * Returns the unit price.
     *
     * @return unit price
     */
    public BigDecimal getUnitPrice() {
        return unitPrice;
    }

    /**
     * Sets the unit price.
     *
     * @param unitPrice unit price
     */
    public void setUnitPrice(BigDecimal unitPrice) {
        this.unitPrice = unitPrice;
    }

    /**
     * Returns the assigned category, or {@code null} if not yet categorized.
     *
     * @return category name
     */
    public String getCategory() {
        return category;
    }

    /**
     * Sets the category.
     *
     * @param category category name
     */
    public void setCategory(String category) {
        this.category = category;
    }

    /**
     * Returns {@code quantity * unitPrice}, rounded to 2 decimals.
     *
     * @return the line total
     */
    @JsonIgnore
    public BigDecimal getLineTotal() {
        if (unitPrice == null) {
            return BigDecimal.ZERO;
        }
        return unitPrice.multiply(BigDecimal.valueOf(quantity)).setScale(2, RoundingMode.HALF_UP);
    }

    /**
     * Returns whether a category has been assigned.
     *
     * @return {@code true} if categorized
     */
    @JsonIgnore
    public boolean isCategorized() {
        return category != null && !category.isBlank();
    }

    /** {@inheritDoc} */
    @Override
    public void validate() throws ValidationException {
        if (name == null || name.isBlank()) {
            throw new ValidationException("Item name must not be empty");
        }
        if (quantity <= 0) {
            throw new ValidationException("Quantity of '" + name + "' must be positive");
        }
        if (unitPrice == null || unitPrice.signum() < 0) {
            throw new ValidationException("Unit price of '" + name + "' must not be negative");
        }
    }

    @Override
    public String toString() {
        return String.format("%-28s %3d x %12s = %12s  [%s]",
                name, quantity, unitPrice.toPlainString(), getLineTotal().toPlainString(),
                isCategorized() ? category : "uncategorized");
    }
}
