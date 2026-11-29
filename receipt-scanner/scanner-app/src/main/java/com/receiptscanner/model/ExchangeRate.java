package com.receiptscanner.model;

import com.fasterxml.jackson.annotation.JsonIgnoreProperties;
import com.fasterxml.jackson.annotation.JsonProperty;

import java.math.BigDecimal;
import java.time.LocalDate;
import java.time.LocalDateTime;

/**
 * An exchange rate: 1 unit of {@code base} equals {@code rate} units of
 * {@code target} on {@code date}. Records where it came from and when it was
 * fetched, matching the REST API's /rates resource.
 */
@JsonIgnoreProperties(ignoreUnknown = true)
public class ExchangeRate {

    private String id;
    private String base;
    private String target;
    private LocalDate date;
    private BigDecimal rate;
    @JsonProperty("sourceURL")
    private String sourceUrl;
    private LocalDateTime retrievalDate;

    /** No-arg constructor required by Jackson. */
    public ExchangeRate() {
    }

    /**
     * Creates a rate retrieved now.
     *
     * @param base      base currency
     * @param target    target currency
     * @param date      date the rate applies to
     * @param rate      units of target per unit of base
     * @param sourceUrl URL the rate was obtained from
     */
    public ExchangeRate(CurrencyCode base, CurrencyCode target, LocalDate date, BigDecimal rate, String sourceUrl) {
        this.base = base.name();
        this.target = target.name();
        this.date = date;
        this.rate = rate;
        this.sourceUrl = sourceUrl;
        this.retrievalDate = LocalDateTime.now();
    }

    /** @return database id (assigned by the REST API), may be {@code null} */
    public String getId() {
        return id;
    }

    /** @param id database id */
    public void setId(String id) {
        this.id = id;
    }

    /** @return base currency code */
    public String getBase() {
        return base;
    }

    /** @param base base currency code */
    public void setBase(String base) {
        this.base = base;
    }

    /** @return target currency code */
    public String getTarget() {
        return target;
    }

    /** @param target target currency code */
    public void setTarget(String target) {
        this.target = target;
    }

    /** @return date the rate applies to */
    public LocalDate getDate() {
        return date;
    }

    /** @param date date the rate applies to */
    public void setDate(LocalDate date) {
        this.date = date;
    }

    /** @return units of target per unit of base */
    public BigDecimal getRate() {
        return rate;
    }

    /** @param rate units of target per unit of base */
    public void setRate(BigDecimal rate) {
        this.rate = rate;
    }

    /** @return URL the rate was obtained from */
    public String getSourceUrl() {
        return sourceUrl;
    }

    /** @param sourceUrl URL the rate was obtained from */
    public void setSourceUrl(String sourceUrl) {
        this.sourceUrl = sourceUrl;
    }

    /** @return when the rate was fetched */
    public LocalDateTime getRetrievalDate() {
        return retrievalDate;
    }

    /** @param retrievalDate when the rate was fetched */
    public void setRetrievalDate(LocalDateTime retrievalDate) {
        this.retrievalDate = retrievalDate;
    }

    @Override
    public String toString() {
        return String.format("1 %s = %s %s on %s (%s)", base, rate == null ? "?" : rate.toPlainString(),
                target, date, sourceUrl);
    }
}
