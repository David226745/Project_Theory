package com.receiptscanner.currency;

import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;
import java.util.ArrayList;
import java.util.List;

/**
 * Composite provider that asks each delegate in order and returns the first
 * success (e.g. Frankfurter, then open.er-api.com, then the LBP table).
 */
public class ChainedRateProvider implements ExchangeRateProvider {

    private final List<ExchangeRateProvider> providers;

    /**
     * Creates the chain.
     *
     * @param providers providers in priority order
     */
    public ChainedRateProvider(List<ExchangeRateProvider> providers) {
        this.providers = List.copyOf(providers);
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Chain" + providers.stream().map(ExchangeRateProvider::getName).toList();
    }

    /** {@inheritDoc} */
    @Override
    public boolean supports(CurrencyCode from, CurrencyCode to) {
        return providers.stream().anyMatch(p -> p.supports(from, to));
    }

    /** {@inheritDoc} */
    @Override
    public ExchangeRate fetchRate(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException {
        List<String> errors = new ArrayList<>();
        for (ExchangeRateProvider p : providers) {
            if (!p.supports(from, to)) {
                continue;
            }
            try {
                return p.fetchRate(from, to, date);
            } catch (RateUnavailableException e) {
                errors.add(e.getMessage());
            }
        }
        throw new RateUnavailableException("No rate for " + from + "->" + to + " on " + date
                + (errors.isEmpty() ? " (no provider supports this pair)" : ": " + String.join("; ", errors)));
    }
}
