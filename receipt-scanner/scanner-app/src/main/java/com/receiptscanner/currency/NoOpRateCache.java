package com.receiptscanner.currency;

import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;
import java.util.Optional;

/**
 * Null-object cache used when the REST API is disabled in the configuration.
 */
public class NoOpRateCache implements RateCache {

    /** {@inheritDoc} */
    @Override
    public String getDescription() {
        return "disabled";
    }

    /** {@inheritDoc} */
    @Override
    public Optional<ExchangeRate> find(CurrencyCode from, CurrencyCode to, LocalDate date) {
        return Optional.empty();
    }

    /** {@inheritDoc} */
    @Override
    public void store(ExchangeRate rate) {
        // nothing to do
    }
}
