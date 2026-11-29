package com.receiptscanner.currency;

import com.fasterxml.jackson.core.type.TypeReference;
import com.fasterxml.jackson.databind.ObjectMapper;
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
import java.util.List;
import java.util.Optional;

/**
 * Rate cache backed by the Spring Boot + MongoDB module's {@code /rates}
 * endpoint. If the API is down, the cache disables itself after the first
 * failure and the app keeps working with web providers only.
 */
public class RestApiRateCache implements RateCache {

    private static final Duration TIMEOUT = Duration.ofSeconds(3);

    private final String ratesUrl;
    private final HttpClient http = HttpClient.newBuilder().connectTimeout(TIMEOUT).build();
    private final ObjectMapper mapper = Mappers.json();
    private boolean available = true;

    /**
     * Creates the cache.
     *
     * @param apiBaseUrl API root, e.g. {@code http://localhost:8080}
     */
    public RestApiRateCache(String apiBaseUrl) {
        String base = apiBaseUrl.endsWith("/") ? apiBaseUrl.substring(0, apiBaseUrl.length() - 1) : apiBaseUrl;
        this.ratesUrl = base + "/rates";
    }

    /** {@inheritDoc} */
    @Override
    public String getDescription() {
        return ratesUrl + (available ? "" : " (unreachable, disabled)");
    }

    /**
     * Tells whether the API answered so far.
     *
     * @return {@code false} after a connection failure
     */
    public boolean isAvailable() {
        return available;
    }

    /** {@inheritDoc} */
    @Override
    public Optional<ExchangeRate> find(CurrencyCode from, CurrencyCode to, LocalDate date) {
        if (!available) {
            return Optional.empty();
        }
        String url = ratesUrl + "?base=" + from + "&target=" + to + "&date=" + date;
        try {
            HttpResponse<String> res = http.send(HttpRequest.newBuilder(URI.create(url)).timeout(TIMEOUT).GET().build(),
                    HttpResponse.BodyHandlers.ofString());
            if (res.statusCode() != 200) {
                return Optional.empty();
            }
            List<ExchangeRate> rates = mapper.readValue(res.body(), new TypeReference<List<ExchangeRate>>() { });
            return rates.stream().findFirst();
        } catch (IOException e) {
            disable(e);
            return Optional.empty();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            return Optional.empty();
        }
    }

    /** {@inheritDoc} */
    @Override
    public void store(ExchangeRate rate) {
        if (!available) {
            return;
        }
        try {
            String json = mapper.writeValueAsString(rate);
            HttpRequest req = HttpRequest.newBuilder(URI.create(ratesUrl)).timeout(TIMEOUT)
                    .header("Content-Type", "application/json")
                    .POST(HttpRequest.BodyPublishers.ofString(json)).build();
            HttpResponse<String> res = http.send(req, HttpResponse.BodyHandlers.ofString());
            if (res.statusCode() >= 300) {
                System.err.println("  (rate cache rejected the rate: HTTP " + res.statusCode() + ")");
            }
        } catch (IOException e) {
            disable(e);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private void disable(Exception e) {
        available = false;
        System.err.println("  (rate cache API at " + ratesUrl + " is unreachable, continuing without it: "
                + e.getClass().getSimpleName() + ")");
    }
}
