package com.receiptscanner.report;

import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.DateRange;

import java.math.BigDecimal;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Immutable result of a report: a list of (group, amount) rows in one
 * reference currency, plus warnings about receipts that could not be included.
 */
public final class Report {

    private final String title;
    private final DateRange range;
    private final CurrencyCode currency;
    private final Map<String, BigDecimal> rows;
    private final List<String> warnings;
    private final int receiptCount;

    /**
     * Creates a report.
     *
     * @param title        report title
     * @param range        date range covered
     * @param currency     reference currency of all amounts
     * @param rows         group to amount, already in display order
     * @param warnings     problems encountered
     * @param receiptCount number of receipts included
     */
    public Report(String title, DateRange range, CurrencyCode currency, Map<String, BigDecimal> rows,
                  List<String> warnings, int receiptCount) {
        this.title = title;
        this.range = range;
        this.currency = currency;
        this.rows = Collections.unmodifiableMap(new LinkedHashMap<>(rows));
        this.warnings = List.copyOf(warnings);
        this.receiptCount = receiptCount;
    }

    /** @return report title */
    public String getTitle() {
        return title;
    }

    /** @return group to amount rows */
    public Map<String, BigDecimal> getRows() {
        return rows;
    }

    /** @return warnings */
    public List<String> getWarnings() {
        return warnings;
    }

    /** @return reference currency */
    public CurrencyCode getCurrency() {
        return currency;
    }

    /**
     * Returns the sum of all rows.
     *
     * @return grand total
     */
    public BigDecimal getGrandTotal() {
        return rows.values().stream().reduce(BigDecimal.ZERO, BigDecimal::add);
    }

    /**
     * Renders the report as a text table with a bar for each row.
     *
     * @return formatted report
     */
    public String format() {
        StringBuilder sb = new StringBuilder();
        sb.append("\n=== ").append(title).append(" (").append(range).append(", in ").append(currency)
                .append(", ").append(receiptCount).append(" receipts) ===\n");
        if (rows.isEmpty()) {
            sb.append("  No expenses in this period.\n");
        }
        BigDecimal total = getGrandTotal();
        for (Map.Entry<String, BigDecimal> e : rows.entrySet()) {
            int bar = total.signum() == 0 ? 0
                    : e.getValue().multiply(BigDecimal.valueOf(30)).divide(total, 0, java.math.RoundingMode.HALF_UP).intValue();
            sb.append(String.format("  %-24s %14s  %s%n", e.getKey(), e.getValue().toPlainString(), "#".repeat(Math.max(0, bar))));
        }
        sb.append(String.format("  %-24s %14s%n", "TOTAL", total.toPlainString()));
        for (String w : warnings) {
            sb.append("  ! ").append(w).append('\n');
        }
        return sb.toString();
    }
}
