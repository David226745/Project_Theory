package com.receiptscanner.currency;

import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;

/**
 * A source of exchange rates.
 */
public interface ExchangeRateProvider {

    /**
     * Returns the provider name.
     *
     * @return name for display
     */
    String getName();

    /**
     * Tells whether this provider can quote the pair at all.
     *
     * @param from base currency
     * @param to   target currency
     * @return {@code true} if supported
     */
    boolean supports(CurrencyCode from, CurrencyCode to);

    /**
     * Returns the rate for converting {@code from} into {@code to} on a date.
     *
     * @param from base currency
     * @param to   target currency
     * @param date the date the rate should apply to
     * @return the rate, including its source URL
     * @throws RateUnavailableException if the pair is unsupported or the source fails
     */
    ExchangeRate fetchRate(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException;
}
