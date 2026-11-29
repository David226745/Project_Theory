package com.receiptscanner.report;

import com.receiptscanner.currency.CurrencyConverter;
import com.receiptscanner.model.Receipt;

import java.math.BigDecimal;
import java.time.YearMonth;
import java.util.Comparator;
import java.util.Map;

/**
 * Spending per month (yyyy-MM), in chronological order.
 */
public class MonthlyReportGenerator extends AbstractGroupingReportGenerator {

    /**
     * Creates the generator.
     *
     * @param converter currency converter
     */
    public MonthlyReportGenerator(CurrencyConverter converter) {
        super(converter);
    }

    /** {@inheritDoc} */
    @Override
    public String getTitle() {
        return "Spending per month";
    }

    /** {@inheritDoc} */
    @Override
    protected Map<String, BigDecimal> split(Receipt receipt) {
        return Map.of(YearMonth.from(receipt.getPurchaseDate()).toString(), receipt.getTotal());
    }

    /** {@inheritDoc} */
    @Override
    protected Comparator<Map.Entry<String, BigDecimal>> order() {
        return Map.Entry.comparingByKey();
    }
}
