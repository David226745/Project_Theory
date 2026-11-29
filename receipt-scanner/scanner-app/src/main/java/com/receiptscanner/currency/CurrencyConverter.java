package com.receiptscanner.currency;

import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;

import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;
import java.time.LocalDate;

/**
 * Converts amounts between currencies using an {@link ExchangeRateProvider}.
 * When no direct rate exists (e.g. LBP to EUR), it converts through USD.
 */
public class CurrencyConverter {

    private static final CurrencyCode PIVOT = CurrencyCode.USD;

    private final ExchangeRateProvider provider;

    /**
     * Creates the converter.
     *
     * @param provider rate source
     */
    public CurrencyConverter(ExchangeRateProvider provider) {
        this.provider = provider;
    }

    /**
     * Returns how many units of {@code to} one unit of {@code from} is worth.
     *
     * @param from source currency
     * @param to   target currency
     * @param date date of the rate (today if {@code null})
     * @return the rate
     * @throws RateUnavailableException if neither a direct nor a USD cross rate is available
     */
    public BigDecimal rate(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException {
        if (from == null || to == null) {
            throw new RateUnavailableException("Currency is missing");
        }
        if (from == to) {
            return BigDecimal.ONE;
        }
        LocalDate d = date == null ? LocalDate.now() : date;
        try {
            return provider.fetchRate(from, to, d).getRate();
        } catch (RateUnavailableException direct) {
            if (from == PIVOT || to == PIVOT) {
                throw direct;
            }
            BigDecimal toPivot = provider.fetchRate(from, PIVOT, d).getRate();
            BigDecimal fromPivot = provider.fetchRate(PIVOT, to, d).getRate();
            return toPivot.multiply(fromPivot, MathContext.DECIMAL64);
        }
    }

    /**
     * Converts an amount, rounded to 2 decimals.
     *
     * @param amount amount in {@code from}
     * @param from   source currency
     * @param to     target currency
     * @param date   date of the rate
     * @return the amount in {@code to}
     * @throws RateUnavailableException if no rate is available
     */
    public BigDecimal convert(BigDecimal amount, CurrencyCode from, CurrencyCode to, LocalDate date)
            throws RateUnavailableException {
        if (amount == null) {
            return BigDecimal.ZERO;
        }
        return amount.multiply(rate(from, to, date)).setScale(2, RoundingMode.HALF_UP);
    }

    /**
     * Returns the description of the underlying provider.
     *
     * @return provider name
     */
    public String describe() {
        return provider.getName();
    }
}
