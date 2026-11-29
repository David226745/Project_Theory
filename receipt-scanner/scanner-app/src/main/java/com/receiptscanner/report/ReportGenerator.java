package com.receiptscanner.report;

import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.DateRange;
import com.receiptscanner.model.Receipt;

import java.util.List;

/**
 * Produces one kind of spending report.
 */
public interface ReportGenerator {

    /**
     * Returns the report title.
     *
     * @return title, e.g. "Spending per category"
     */
    String getTitle();

    /**
     * Builds the report.
     *
     * @param receipts  all receipts (filtered by the range inside)
     * @param range     dates to include
     * @param reference currency all amounts are converted to
     * @return the report
     */
    Report generate(List<Receipt> receipts, DateRange range, CurrencyCode reference);
}
