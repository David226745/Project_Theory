package com.receiptscanner.report;

import com.receiptscanner.currency.CurrencyConverter;
import com.receiptscanner.model.Receipt;

import java.math.BigDecimal;
import java.util.Map;

/**
 * Spending per store.
 */
public class StoreReportGenerator extends AbstractGroupingReportGenerator {

    /**
     * Creates the generator.
     *
     * @param converter currency converter
     */
    public StoreReportGenerator(CurrencyConverter converter) {
        super(converter);
    }

    /** {@inheritDoc} */
    @Override
    public String getTitle() {
        return "Spending per store";
    }

    /** {@inheritDoc} */
    @Override
    protected Map<String, BigDecimal> split(Receipt receipt) {
        String store = receipt.getStoreName() == null ? "Unknown store" : receipt.getStoreName();
        return Map.of(store, receipt.getTotal());
    }
}
