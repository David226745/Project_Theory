package com.receiptscanner.cli;

import com.receiptscanner.model.CurrencyCode;

import java.io.IOException;
import java.io.Reader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Properties;

/**
 * Application settings, read from {@code config.properties} in the working
 * directory. Any key can be overridden with a JVM system property
 * ({@code -Docr.tessdata=...}); the tessdata path also falls back to the
 * {@code TESSDATA_PREFIX} environment variable.
 */
public final class AppConfig {

    private final Properties props = new Properties();

    private AppConfig() {
    }

    /**
     * Loads the configuration file if present.
     *
     * @param file the properties file
     * @return the configuration (defaults when the file is missing)
     */
    public static AppConfig load(Path file) {
        AppConfig cfg = new AppConfig();
        if (Files.isRegularFile(file)) {
            try (Reader r = Files.newBufferedReader(file, StandardCharsets.UTF_8)) {
                cfg.props.load(r);
            } catch (IOException e) {
                System.err.println("Warning: could not read " + file + ", using defaults (" + e.getMessage() + ")");
            }
        }
        return cfg;
    }

    private String get(String key, String def) {
        String v = System.getProperty(key, props.getProperty(key));
        return v == null || v.isBlank() ? def : v.trim();
    }

    /** @return folder holding the Tesseract {@code *.traineddata} files */
    public String tessdataPath() {
        String env = System.getenv("TESSDATA_PREFIX");
        return get("ocr.tessdata", env != null ? env : "C:/Program Files/Tesseract-OCR/tessdata");
    }

    /** @return Tesseract language(s), e.g. {@code eng} */
    public String ocrLanguage() {
        return get("ocr.language", "eng");
    }

    /** @return folder for expenses and rules */
    public Path dataDir() {
        return Path.of(get("data.dir", "data"));
    }

    /** @return default reference currency for reports */
    public CurrencyCode referenceCurrency() {
        return CurrencyCode.fromText(get("currency.reference", "USD")).orElse(CurrencyCode.USD);
    }

    /** @return currency assumed when a receipt shows none */
    public CurrencyCode defaultReceiptCurrency() {
        return CurrencyCode.fromText(get("currency.default", "USD")).orElse(CurrencyCode.USD);
    }

    /** @return Frankfurter API root */
    public String frankfurterUrl() {
        return get("rates.frankfurter.url", "https://api.frankfurter.app");
    }

    /** @return open.er-api.com root */
    public String openErApiUrl() {
        return get("rates.openerapi.url", "https://open.er-api.com/v6/latest");
    }

    /** @return {@code true} to use the Spring Boot API as a rate cache */
    public boolean apiCacheEnabled() {
        return Boolean.parseBoolean(get("api.enabled", "true"));
    }

    /** @return Spring Boot API root */
    public String apiBaseUrl() {
        return get("api.url", "http://localhost:8080");
    }
}
