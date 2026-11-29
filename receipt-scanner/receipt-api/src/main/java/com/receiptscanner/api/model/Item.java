package com.receiptscanner.api.model;

import jakarta.validation.constraints.DecimalMin;
import jakarta.validation.constraints.Min;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotNull;

import java.math.BigDecimal;

/**
 * A line item embedded in a {@link Receipt} document.
 */
public class Item {

    @NotBlank
    private String name;
    @Min(1)
    private int quantity = 1;
    @NotNull
    @DecimalMin("0")
    private BigDecimal unitPrice;
    private String category;

    /** @return item name */
    public String getName() {
        return name;
    }

    /** @param name item name */
    public void setName(String name) {
        this.name = name;
    }

    /** @return quantity */
    public int getQuantity() {
        return quantity;
    }

    /** @param quantity quantity */
    public void setQuantity(int quantity) {
        this.quantity = quantity;
    }

    /** @return unit price */
    public BigDecimal getUnitPrice() {
        return unitPrice;
    }

    /** @param unitPrice unit price */
    public void setUnitPrice(BigDecimal unitPrice) {
        this.unitPrice = unitPrice;
    }

    /** @return category */
    public String getCategory() {
        return category;
    }

    /** @param category category */
    public void setCategory(String category) {
        this.category = category;
    }
}
