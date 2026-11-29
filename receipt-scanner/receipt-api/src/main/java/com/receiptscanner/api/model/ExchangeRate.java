package com.receiptscanner.api.model;

import com.fasterxml.jackson.annotation.JsonProperty;
import jakarta.validation.constraints.DecimalMin;
import jakarta.validation.constraints.NotBlank;
import jakarta.validation.constraints.NotNull;
import jakarta.validation.constraints.Pattern;
import org.springframework.data.annotation.Id;
import org.springframework.data.mongodb.core.index.CompoundIndex;
import org.springframework.data.mongodb.core.mapping.Document;

import java.math.BigDecimal;
import java.time.LocalDate;
import java.time.LocalDateTime;

/**
 * Cached exchange rate stored in the {@code rates} collection: 1 {@code base}
 * = {@code rate} {@code target} on {@code date}, fetched from {@code sourceURL}.
 */
@Document("rates")
@CompoundIndex(name = "pair_date", def = "{'base': 1, 'target': 1, 'date': 1}", unique = true)
public class ExchangeRate implements Identifiable {

    @Id
    private String id;
    @NotBlank
    @Pattern(regexp = "[A-Z]{3}")
    private String base;
    @NotBlank
    @Pattern(regexp = "[A-Z]{3}")
    private String target;
    @NotNull
    private LocalDate date;
    @NotNull
    @DecimalMin(value = "0", inclusive = false)
    private BigDecimal rate;
    @JsonProperty("sourceURL")
    private String sourceURL;
    private LocalDateTime retrievalDate;

    /** {@inheritDoc} */
    @Override
    public String getId() {
        return id;
    }

    /** {@inheritDoc} */
    @Override
    public void setId(String id) {
        this.id = id;
    }

    /** @return base currency */
    public String getBase() {
        return base;
    }

    /** @param base base currency */
    public void setBase(String base) {
        this.base = base;
    }

    /** @return target currency */
    public String getTarget() {
        return target;
    }

    /** @param target target currency */
    public void setTarget(String target) {
        this.target = target;
    }

    /** @return rate date */
    public LocalDate getDate() {
        return date;
    }

    /** @param date rate date */
    public void setDate(LocalDate date) {
        this.date = date;
    }

    /** @return the rate */
    public BigDecimal getRate() {
        return rate;
    }

    /** @param rate the rate */
    public void setRate(BigDecimal rate) {
        this.rate = rate;
    }

    /** @return URL the rate came from */
    public String getSourceURL() {
        return sourceURL;
    }

    /** @param sourceURL URL the rate came from */
    public void setSourceURL(String sourceURL) {
        this.sourceURL = sourceURL;
    }

    /** @return when the rate was retrieved */
    public LocalDateTime getRetrievalDate() {
        return retrievalDate;
    }

    /** @param retrievalDate when the rate was retrieved */
    public void setRetrievalDate(LocalDateTime retrievalDate) {
        this.retrievalDate = retrievalDate;
    }
}
