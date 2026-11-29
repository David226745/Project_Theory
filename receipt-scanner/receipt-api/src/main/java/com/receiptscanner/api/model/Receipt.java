package com.receiptscanner.api.model;

import jakarta.validation.Valid;
import jakarta.validation.constraints.DecimalMin;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.PastOrPresent;
import jakarta.validation.constraints.Pattern;
import org.springframework.data.annotation.Id;
import org.springframework.data.mongodb.core.index.Indexed;
import org.springframework.data.mongodb.core.mapping.Document;

import java.math.BigDecimal;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.List;

/**
 * Receipt document stored in the {@code receipts} collection.
 */
@Document("receipts")
public class Receipt implements Identifiable {

    @Id
    private String id;
    @NotBlank
    private String storeName;
    @NotNull
    @PastOrPresent
    @Indexed
    private LocalDate purchaseDate;
    @Valid
    private List<Item> items = new ArrayList<>();
    @NotNull
    @DecimalMin("0")
    private BigDecimal totalAmount;
    @NotBlank
    @Pattern(regexp = "[A-Z]{3}", message = "must be a 3-letter ISO code such as USD")
    private String currency;
    private String category;

    /** {@inheritDoc} */
    @Override
    public String getId() {
        return id;
    }

    /** {@inheritDoc} */
    @Override
    public void setId(String id) {
        this.id = id;
    }

    /** @return store name */
    public String getStoreName() {
        return storeName;
    }

    /** @param storeName store name */
    public void setStoreName(String storeName) {
        this.storeName = storeName;
    }

    /** @return purchase date */
    public LocalDate getPurchaseDate() {
        return purchaseDate;
    }

    /** @param purchaseDate purchase date */
    public void setPurchaseDate(LocalDate purchaseDate) {
        this.purchaseDate = purchaseDate;
    }

    /** @return items */
    public List<Item> getItems() {
        return items;
    }

    /** @param items items */
    public void setItems(List<Item> items) {
        this.items = items == null ? new ArrayList<>() : items;
    }

    /** @return total amount */
    public BigDecimal getTotalAmount() {
        return totalAmount;
    }

    /** @param totalAmount total amount */
    public void setTotalAmount(BigDecimal totalAmount) {
        this.totalAmount = totalAmount;
    }

    /** @return ISO currency code */
    public String getCurrency() {
        return currency;
    }

    /** @param currency ISO currency code */
    public void setCurrency(String currency) {
        this.currency = currency;
    }

    /** @return main category */
    public String getCategory() {
        return category;
    }

    /** @param category main category */
    public void setCategory(String category) {
        this.category = category;
    }
}
