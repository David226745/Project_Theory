package com.receiptscanner.model;

import com.fasterxml.jackson.annotation.JsonIgnore;
import com.fasterxml.jackson.dataformat.xml.annotation.JacksonXmlElementWrapper;
import com.fasterxml.jackson.dataformat.xml.annotation.JacksonXmlProperty;
import com.receiptscanner.exception.ValidationException;

import java.math.BigDecimal;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * A scanned receipt (an "expense"): where and when it was bought, the line
 * items, VAT, total and the currency it was paid in.
 */
public class Receipt extends BaseEntity {

    private String storeName;
    private LocalDate purchaseDate;
    private List<LineItem> items = new ArrayList<>();
    private BigDecimal vat = BigDecimal.ZERO;
    private BigDecimal total = BigDecimal.ZERO;
    private CurrencyCode currency = CurrencyCode.USD;
    private String sourceFile;
    @JsonIgnore
    private String rawText;

    /** No-arg constructor required by Jackson. */
    public Receipt() {
        super();
    }

    /**
     * Returns the store name.
     *
     * @return store name
     */
    public String getStoreName() {
        return storeName;
    }

    /**
     * Sets the store name.
     *
     * @param storeName store name
     */
    public void setStoreName(String storeName) {
        this.storeName = storeName == null ? null : storeName.trim();
    }

    /**
     * Returns the purchase date.
     *
     * @return purchase date
     */
    public LocalDate getPurchaseDate() {
        return purchaseDate;
    }

    /**
     * Sets the purchase date.
     *
     * @param purchaseDate purchase date
     */
    public void setPurchaseDate(LocalDate purchaseDate) {
        this.purchaseDate = purchaseDate;
    }

    /**
     * Returns a read-only view of the items.
     *
     * @return items
     */
    @JacksonXmlElementWrapper(localName = "items")
    @JacksonXmlProperty(localName = "item")
    public List<LineItem> getItems() {
        return Collections.unmodifiableList(items);
    }

    /**
     * Replaces all items.
     *
     * @param items new items ({@code null} clears the list)
     */
    public void setItems(List<LineItem> items) {
        this.items = items == null ? new ArrayList<>() : new ArrayList<>(items);
    }

    /**
     * Appends an item.
     *
     * @param item the item to add
     */
    public void addItem(LineItem item) {
        if (item != null) {
            items.add(item);
        }
    }

    /**
     * Removes the item at the given index.
     *
     * @param index zero-based index
     * @return the removed item
     * @throws IndexOutOfBoundsException if the index is invalid
     */
    public LineItem removeItem(int index) {
        return items.remove(index);
    }

    /**
     * Returns the VAT amount.
     *
     * @return VAT
     */
    public BigDecimal getVat() {
        return vat;
    }

    /**
     * Sets the VAT amount.
     *
     * @param vat VAT
     */
    public void setVat(BigDecimal vat) {
        this.vat = vat == null ? BigDecimal.ZERO : vat;
    }

    /**
     * Returns the receipt total.
     *
     * @return total
     */
    public BigDecimal getTotal() {
        return total;
    }

    /**
     * Sets the receipt total.
     *
     * @param total total
     */
    public void setTotal(BigDecimal total) {
        this.total = total;
    }

    /**
     * Returns the currency the receipt was paid in.
     *
     * @return currency
     */
    public CurrencyCode getCurrency() {
        return currency;
    }

    /**
     * Sets the currency.
     *
     * @param currency currency
     */
    public void setCurrency(CurrencyCode currency) {
        this.currency = currency;
    }

    /**
     * Returns the file the receipt was scanned from, if any.
     *
     * @return source file path
     */
    public String getSourceFile() {
        return sourceFile;
    }

    /**
     * Sets the source file path.
     *
     * @param sourceFile source file path
     */
    public void setSourceFile(String sourceFile) {
        this.sourceFile = sourceFile;
    }

    /**
     * Returns the raw OCR text (not persisted).
     *
     * @return raw text
     */
    public String getRawText() {
        return rawText;
    }

    /**
     * Sets the raw OCR text.
     *
     * @param rawText raw text
     */
    public void setRawText(String rawText) {
        this.rawText = rawText;
    }

    /**
     * Returns the sum of all line totals.
     *
     * @return items subtotal
     */
    @JsonIgnore
    public BigDecimal getItemsSubtotal() {
        return items.stream().map(LineItem::getLineTotal).reduce(BigDecimal.ZERO, BigDecimal::add);
    }

    /**
     * Returns the dominant category: the one with the highest spending among
     * the items, or "Uncategorized" if none are categorized.
     *
     * @return dominant category
     */
    @JsonIgnore
    public String getCategory() {
        Map<String, BigDecimal> sums = new HashMap<>();
        for (LineItem i : items) {
            if (i.isCategorized()) {
                sums.merge(i.getCategory(), i.getLineTotal(), BigDecimal::add);
            }
        }
        return sums.entrySet().stream()
                .max(Map.Entry.comparingByValue(Comparator.naturalOrder()))
                .map(Map.Entry::getKey)
                .orElse("Uncategorized");
    }

    /**
     * Returns whether every item has a category.
     *
     * @return {@code true} if fully categorized
     */
    @JsonIgnore
    public boolean isFullyCategorized() {
        return items.stream().allMatch(LineItem::isCategorized);
    }

    /** {@inheritDoc} */
    @Override
    public void validate() throws ValidationException {
        if (storeName == null || storeName.isBlank()) {
            throw new ValidationException("Store name is missing");
        }
        if (purchaseDate == null) {
            throw new ValidationException("Purchase date is missing");
        }
        if (purchaseDate.isAfter(LocalDate.now())) {
            throw new ValidationException("Purchase date " + purchaseDate + " is in the future");
        }
        if (currency == null) {
            throw new ValidationException("Currency is missing");
        }
        if (total == null || total.signum() < 0) {
            throw new ValidationException("Total must be zero or positive");
        }
        if (vat != null && vat.signum() < 0) {
            throw new ValidationException("VAT must not be negative");
        }
        for (LineItem item : items) {
            item.validate();
        }
    }

    @Override
    public String toString() {
        return String.format("[%s] %-20s %s %14s %s  (%d items, %s)",
                shortId(), storeName, purchaseDate, total == null ? "?" : total.toPlainString(),
                currency, items.size(), getCategory());
    }
}
