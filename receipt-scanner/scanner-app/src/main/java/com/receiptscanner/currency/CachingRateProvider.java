package com.receiptscanner.currency;

import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;
import java.util.HashMap;
import java.util.Map;
import java.util.Optional;

/**
 * Decorator that checks an in-memory map, then the persistent
 * {@link RateCache} (the /rates API), before calling the wrapped provider;
 * newly fetched rates are stored in both with their source URL.
 */
public class CachingRateProvider implements ExchangeRateProvider {

    private final ExchangeRateProvider delegate;
    private final RateCache cache;
    private final Map<String, ExchangeRate> memory = new HashMap<>();

    /**
     * Creates the decorator.
     *
     * @param delegate provider used on a cache miss
     * @param cache    persistent cache
     */
    public CachingRateProvider(ExchangeRateProvider delegate, RateCache cache) {
        this.delegate = delegate;
        this.cache = cache;
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Cached(" + delegate.getName() + ", cache: " + cache.getDescription() + ")";
    }

    /** {@inheritDoc} */
    @Override
    public boolean supports(CurrencyCode from, CurrencyCode to) {
        return delegate.supports(from, to);
    }

    /** {@inheritDoc} */
    @Override
    public ExchangeRate fetchRate(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException {
        String key = from + ">" + to + "@" + date;
        ExchangeRate hit = memory.get(key);
        if (hit != null) {
            return hit;
        }
        Optional<ExchangeRate> cached = cache.find(from, to, date);
        if (cached.isPresent()) {
            memory.put(key, cached.get());
            return cached.get();
        }
        ExchangeRate fresh = delegate.fetchRate(from, to, date);
        fresh.setDate(date);
        cache.store(fresh);
        memory.put(key, fresh);
        return fresh;
    }
}
