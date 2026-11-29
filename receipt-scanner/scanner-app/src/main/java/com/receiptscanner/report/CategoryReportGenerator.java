package com.receiptscanner.report;

import com.receiptscanner.currency.CurrencyConverter;
import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;

import java.math.BigDecimal;
import java.math.MathContext;
import java.util.HashMap;
import java.util.Map;

/**
 * Spending per category. Each item's share of the receipt total (VAT
 * included, proportionally) goes to the item's category.
 */
public class CategoryReportGenerator extends AbstractGroupingReportGenerator {

    private static final String UNCATEGORIZED = "Uncategorized";

    /**
     * Creates the generator.
     *
     * @param converter currency converter
     */
    public CategoryReportGenerator(CurrencyConverter converter) {
        super(converter);
    }

    /** {@inheritDoc} */
    @Override
    public String getTitle() {
        return "Spending per category";
    }

    /** {@inheritDoc} */
    @Override
    protected Map<String, BigDecimal> split(Receipt receipt) {
        Map<String, BigDecimal> parts = new HashMap<>();
        BigDecimal subtotal = receipt.getItemsSubtotal();
        if (receipt.getItems().isEmpty() || subtotal.signum() == 0) {
            parts.put(receipt.getCategory(), receipt.getTotal());
            return parts;
        }
        BigDecimal factor = receipt.getTotal().divide(subtotal, MathContext.DECIMAL64);
        for (LineItem item : receipt.getItems()) {
            String key = item.isCategorized() ? item.getCategory() : UNCATEGORIZED;
            parts.merge(key, item.getLineTotal().multiply(factor), BigDecimal::add);
        }
        return parts;
    }
}
