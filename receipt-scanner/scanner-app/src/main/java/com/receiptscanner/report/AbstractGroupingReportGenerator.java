package com.receiptscanner.report;

import com.receiptscanner.currency.CurrencyConverter;
import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.DateRange;
import com.receiptscanner.model.Receipt;

import java.math.BigDecimal;
import java.math.RoundingMode;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Template for reports that group spending by a key. Filters receipts by
 * date, converts each receipt to the reference currency at the rate of its
 * purchase date, sums per key and sorts. Subclasses only decide how a
 * receipt's total is split into keys.
 */
public abstract class AbstractGroupingReportGenerator implements ReportGenerator {

    private final CurrencyConverter converter;

    /**
     * Creates the generator.
     *
     * @param converter converter to the reference currency
     */
    protected AbstractGroupingReportGenerator(CurrencyConverter converter) {
        this.converter = converter;
    }

    /** {@inheritDoc} */
    @Override
    public final Report generate(List<Receipt> receipts, DateRange range, CurrencyCode reference) {
        Map<String, BigDecimal> sums = new HashMap<>();
        List<String> warnings = new ArrayList<>();
        int included = 0;
        for (Receipt r : receipts) {
            if (!range.contains(r.getPurchaseDate())) {
                continue;
            }
            BigDecimal rate;
            try {
                rate = converter.rate(r.getCurrency(), reference, r.getPurchaseDate());
            } catch (RateUnavailableException e) {
                warnings.add("Skipped " + r.getStoreName() + " (" + r.getPurchaseDate() + "): " + e.getMessage());
                continue;
            }
            included++;
            for (Map.Entry<String, BigDecimal> part : split(r).entrySet()) {
                BigDecimal converted = part.getValue().multiply(rate).setScale(2, RoundingMode.HALF_UP);
                sums.merge(part.getKey(), converted, BigDecimal::add);
            }
        }
        List<Map.Entry<String, BigDecimal>> entries = new ArrayList<>(sums.entrySet());
        entries.sort(order());
        Map<String, BigDecimal> ordered = new LinkedHashMap<>();
        entries.forEach(e -> ordered.put(e.getKey(), e.getValue()));
        return new Report(getTitle(), range, reference, ordered, warnings, included);
    }

    /**
     * Splits a receipt's total among report keys, in the receipt's currency.
     *
     * @param receipt the receipt
     * @return key to amount; amounts should add up to the receipt total
     */
    protected abstract Map<String, BigDecimal> split(Receipt receipt);

    /**
     * Row order; by default largest amount first.
     *
     * @return comparator over rows
     */
    protected Comparator<Map.Entry<String, BigDecimal>> order() {
        return Map.Entry.<String, BigDecimal>comparingByValue().reversed();
    }
}
