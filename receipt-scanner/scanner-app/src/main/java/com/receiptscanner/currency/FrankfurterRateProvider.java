package com.receiptscanner.currency;

import com.fasterxml.jackson.databind.JsonNode;
import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;
import java.util.EnumSet;
import java.util.Set;

/**
 * Historical rates from the free Frankfurter API (European Central Bank
 * reference rates). Uses the receipt's date; for weekends and holidays the
 * API returns the previous working day. Does not cover LBP.
 */
public class FrankfurterRateProvider extends AbstractHttpRateProvider {

    private static final Set<CurrencyCode> SUPPORTED = EnumSet.of(
            CurrencyCode.USD, CurrencyCode.EUR, CurrencyCode.GBP, CurrencyCode.CHF, CurrencyCode.CAD, CurrencyCode.JPY);

    private final String baseUrl;

    /**
     * Creates the provider.
     *
     * @param baseUrl API root, e.g. {@code https://api.frankfurter.app}
     */
    public FrankfurterRateProvider(String baseUrl) {
        this.baseUrl = baseUrl.endsWith("/") ? baseUrl.substring(0, baseUrl.length() - 1) : baseUrl;
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Frankfurter (ECB)";
    }

    /** {@inheritDoc} */
    @Override
    public boolean supports(CurrencyCode from, CurrencyCode to) {
        return SUPPORTED.contains(from) && SUPPORTED.contains(to);
    }

    /** {@inheritDoc} */
    @Override
    protected ExchangeRate doFetch(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException {
        String url = baseUrl + "/" + date + "?from=" + from + "&to=" + to;
        JsonNode rate = getJson(url).path("rates").path(to.name());
        if (!rate.isNumber()) {
            throw new RateUnavailableException("Frankfurter has no " + from + "->" + to + " rate for " + date);
        }
        return new ExchangeRate(from, to, date, rate.decimalValue(), url);
    }
}
