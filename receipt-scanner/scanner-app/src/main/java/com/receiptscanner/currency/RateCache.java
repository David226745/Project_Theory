package com.receiptscanner.currency;

import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;
import java.util.Optional;

/**
 * Persistent store of previously fetched exchange rates. Implementations
 * never throw: a broken cache only means the rate is fetched from the web.
 */
public interface RateCache {

    /**
     * Returns a description of where the cache lives.
     *
     * @return cache description
     */
    String getDescription();

    /**
     * Looks up a cached rate.
     *
     * @param from base currency
     * @param to   target currency
     * @param date rate date
     * @return the cached rate, if present
     */
    Optional<ExchangeRate> find(CurrencyCode from, CurrencyCode to, LocalDate date);

    /**
     * Stores a rate (with its source URL).
     *
     * @param rate the rate
     */
    void store(ExchangeRate rate);
}
