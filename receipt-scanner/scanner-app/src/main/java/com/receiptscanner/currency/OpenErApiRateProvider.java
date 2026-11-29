package com.receiptscanner.currency;

import com.fasterxml.jackson.databind.JsonNode;
import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;

import java.time.LocalDate;

/**
 * Second source: the free, keyless ExchangeRate-API "open access" endpoint
 * (open.er-api.com). It covers LBP and every other currency, but the free
 * tier only serves the latest rate, so for old receipts the current rate is
 * used as an approximation (the stored date is the receipt date so the cache
 * can find it again; the source URL shows where it came from).
 */
public class OpenErApiRateProvider extends AbstractHttpRateProvider {

    private final String baseUrl;

    /**
     * Creates the provider.
     *
     * @param baseUrl API root, e.g. {@code https://open.er-api.com/v6/latest}
     */
    public OpenErApiRateProvider(String baseUrl) {
        this.baseUrl = baseUrl.endsWith("/") ? baseUrl.substring(0, baseUrl.length() - 1) : baseUrl;
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "ExchangeRate-API (open.er-api.com)";
    }

    /** {@inheritDoc} */
    @Override
    public boolean supports(CurrencyCode from, CurrencyCode to) {
        return true;
    }

    /** {@inheritDoc} */
    @Override
    protected ExchangeRate doFetch(CurrencyCode from, CurrencyCode to, LocalDate date) throws RateUnavailableException {
        String url = baseUrl + "/" + from;
        JsonNode body = getJson(url);
        if (!"success".equals(body.path("result").asText())) {
            throw new RateUnavailableException("open.er-api.com error: " + body.path("error-type").asText("unknown"));
        }
        JsonNode rate = body.path("rates").path(to.name());
        if (!rate.isNumber()) {
            throw new RateUnavailableException("open.er-api.com has no rate for " + to);
        }
        return new ExchangeRate(from, to, date, rate.decimalValue(), url);
    }
}
