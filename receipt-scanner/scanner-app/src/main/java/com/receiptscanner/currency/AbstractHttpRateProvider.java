package com.receiptscanner.currency;

import com.fasterxml.jackson.databind.JsonNode;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.receiptscanner.exception.RateUnavailableException;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.ExchangeRate;
import com.receiptscanner.util.Mappers;

import java.io.IOException;
import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.time.Duration;
import java.time.LocalDate;

/**
 * Base for providers that read rates from a JSON web API. Validates the
 * request, performs the HTTP call and turns every failure into a
 * {@link RateUnavailableException}.
 */
public abstract class AbstractHttpRateProvider implements ExchangeRateProvider {

    private static final Duration TIMEOUT = Duration.ofSeconds(10);

    private final HttpClient http = HttpClient.newBuilder().connectTimeout(TIMEOUT).build();
    private final ObjectMapper mapper = Mappers.json();

    /** {@inheritDoc} */
    @Override
    public final ExchangeRate fetchRate(CurrencyCode from, CurrencyCode to, LocalDate date)
            throws RateUnavailableException {
        if (from == null || to == null) {
            throw new RateUnavailableException("Both currencies are required");
        }
        if (!supports(from, to)) {
            throw new RateUnavailableException(getName() + " does not support " + from + " -> " + to);
        }
        LocalDate effective = date == null || date.isAfter(LocalDate.now()) ? LocalDate.now() : date;
        return doFetch(from, to, effective);
    }

    /**
     * Fetches the rate for a supported pair.
     *
     * @param from base currency
     * @param to   target currency
     * @param date date (never in the future)
     * @return the rate
     * @throws RateUnavailableException on any failure
     */
    protected abstract ExchangeRate doFetch(CurrencyCode from, CurrencyCode to, LocalDate date)
            throws RateUnavailableException;

    /**
     * GETs a URL and parses the body as JSON.
     *
     * @param url the URL
     * @return the parsed body
     * @throws RateUnavailableException on network error, non-200 status or bad JSON
     */
    protected JsonNode getJson(String url) throws RateUnavailableException {
        HttpRequest request = HttpRequest.newBuilder(URI.create(url))
                .timeout(TIMEOUT)
                .header("Accept", "application/json")
                .GET().build();
        try {
            HttpResponse<String> response = http.send(request, HttpResponse.BodyHandlers.ofString());
            if (response.statusCode() != 200) {
                throw new RateUnavailableException(getName() + " returned HTTP " + response.statusCode() + " for " + url);
            }
            return mapper.readTree(response.body());
        } catch (IOException e) {
            throw new RateUnavailableException(getName() + " is unreachable: " + e.getMessage(), e);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new RateUnavailableException("Interrupted while contacting " + getName(), e);
        }
    }
}
