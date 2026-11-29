package com.receiptscanner.currency;

import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.math.BigDecimal;
import java.math.MathContext;
import java.time.LocalDate;

/**
 * Offline fallback for the Lebanese pound, which Frankfurter does not cover.
 * Uses the official USD/LBP rate in force on the receipt date:
 * 1,507.5 until 31 Jan 2023, 15,000 until 31 Jan 2024, then 89,500.
 * Other pairs involving LBP (e.g. EUR) are handled by the converter through USD.
 */
public class LbpOfficialRateProvider implements ExchangeRateProvider {

    /** Pseudo-URL recorded as the source of these rates. */
    public static final String SOURCE = "offline:lbp-official-rate-table";

    private static final LocalDate RATE_15000_FROM = LocalDate.of(2023, 2, 1);
    private static final LocalDate RATE_89500_FROM = LocalDate.of(2024, 2, 1);

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "LBP official rate table (offline)";
    }

    /** {@inheritDoc} */
    @Override
    public boolean supports(CurrencyCode from, CurrencyCode to) {
        return (from == CurrencyCode.USD && to == CurrencyCode.LBP) || (from == CurrencyCode.LBP && to == CurrencyCode.USD);
    }

    /** {@inheritDoc} */
    @Override
    public ExchangeRate fetchRate(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException {
        if (!supports(from, to)) {
            throw new RateUnavailableException(getName() + " only covers USD <-> LBP");
        }
        LocalDate d = date == null ? LocalDate.now() : date;
        BigDecimal lbpPerUsd = usdToLbp(d);
        BigDecimal rate = from == CurrencyCode.USD ? lbpPerUsd : BigDecimal.ONE.divide(lbpPerUsd, MathContext.DECIMAL64);
        return new ExchangeRate(from, to, d, rate, SOURCE);
    }

    private static BigDecimal usdToLbp(LocalDate date) {
        if (date.isBefore(RATE_15000_FROM)) {
            return new BigDecimal("1507.5");
        }
        if (date.isBefore(RATE_89500_FROM)) {
            return new BigDecimal("15000");
        }
        return new BigDecimal("89500");
    }
}
