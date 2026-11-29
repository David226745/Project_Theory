package com.receiptscanner.categorization;

import com.receiptscanner.exception.CategorizationException;

import java.io.IOException;
import java.io.Reader;
import java.io.Writer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Collections;
import java.util.Locale;
import java.util.Map;
import java.util.Optional;
import java.util.Properties;
import java.util.TreeMap;

/**
 * Stores categorization rules in a properties file so that categories the
 * user teaches the app are remembered between runs. Keys look like
 * {@code keyword.milk=Groceries} or {@code store.pharmacy=Health}.
 */
public class CategoryRuleRepository {

    private static final String KEYWORD_PREFIX = "keyword.";
    private static final String STORE_PREFIX = "store.";

    private final Path file;
    private final Map<String, String> keywordRules = new TreeMap<>();
    private final Map<String, String> storeRules = new TreeMap<>();

    /**
     * Creates the repository and loads the file; if it does not exist it is
     * created with a set of default rules.
     *
     * @param file rules file
     * @throws CategorizationException if the file exists but cannot be read
     */
    public CategoryRuleRepository(Path file) throws CategorizationException {
        this.file = file;
        if (Files.exists(file)) {
            load();
        } else {
            seedDefaults();
            save();
        }
    }

    private void load() throws CategorizationException {
        Properties props = new Properties();
        try (Reader r = Files.newBufferedReader(file, StandardCharsets.UTF_8)) {
            props.load(r);
        } catch (IOException e) {
            throw new CategorizationException("Cannot read category rules from " + file, e);
        }
        for (String key : props.stringPropertyNames()) {
            String value = props.getProperty(key).trim();
            if (key.startsWith(KEYWORD_PREFIX)) {
                keywordRules.put(normalize(key.substring(KEYWORD_PREFIX.length())), value);
            } else if (key.startsWith(STORE_PREFIX)) {
                storeRules.put(normalize(key.substring(STORE_PREFIX.length())), value);
            }
        }
    }

    /**
     * Writes all rules back to the file.
     *
     * @throws CategorizationException if the file cannot be written
     */
    public void save() throws CategorizationException {
        Properties props = new Properties();
        keywordRules.forEach((k, v) -> props.setProperty(KEYWORD_PREFIX + k, v));
        storeRules.forEach((k, v) -> props.setProperty(STORE_PREFIX + k, v));
        try {
            if (file.getParent() != null) {
                Files.createDirectories(file.getParent());
            }
            try (Writer w = Files.newBufferedWriter(file, StandardCharsets.UTF_8)) {
                props.store(w, "Receipt Scanner categorization rules (keyword.<word>=Category, store.<name>=Category)");
            }
        } catch (IOException e) {
            throw new CategorizationException("Cannot save category rules to " + file, e);
        }
    }

    private void seedDefaults() {
        String[][] keywords = {
                {"milk", "Groceries"}, {"bread", "Groceries"}, {"baguette", "Groceries"}, {"cheese", "Groceries"},
                {"labneh", "Groceries"}, {"tomato", "Groceries"}, {"banana", "Groceries"}, {"egg", "Groceries"},
                {"coca-cola", "Beverages"}, {"pepsi", "Beverages"}, {"water", "Beverages"}, {"juice", "Beverages"}, {"coffee", "Beverages"},
                {"shampoo", "Personal Care"}, {"soap", "Household"}, {"detergent", "Household"},
                {"battery", "Electronics"}, {"batteries", "Electronics"}, {"notebook", "Stationery"},
                {"pen", "Stationery"}, {"fuel", "Transport"}, {"diesel", "Transport"}};
        for (String[] k : keywords) {
            keywordRules.put(k[0], k[1]);
        }
        storeRules.put("pharmacy", "Health");
        storeRules.put("shell", "Transport");
        storeRules.put("starbucks", "Restaurants");
    }

    /**
     * Finds the category of the first keyword contained in the item name.
     * Longer keywords are tried first so "batteries" beats "batter".
     *
     * @param itemName item name
     * @return the category, if a keyword matches
     */
    public Optional<String> findByKeyword(String itemName) {
        return findContained(keywordRules, itemName);
    }

    /**
     * Finds the category for a store whose name contains a store rule.
     *
     * @param storeName store name
     * @return the category, if a rule matches
     */
    public Optional<String> findByStore(String storeName) {
        return findContained(storeRules, storeName);
    }

    private static Optional<String> findContained(Map<String, String> rules, String text) {
        if (text == null || text.isBlank()) {
            return Optional.empty();
        }
        String t = normalize(text);
        return rules.entrySet().stream()
                .filter(e -> t.contains(e.getKey()))
                .max((a, b) -> Integer.compare(a.getKey().length(), b.getKey().length()))
                .map(Map.Entry::getValue);
    }

    /**
     * Adds or replaces a keyword rule and saves the file.
     *
     * @param keyword  keyword (case-insensitive)
     * @param category category name
     * @throws CategorizationException if the input is blank or saving fails
     */
    public void addKeywordRule(String keyword, String category) throws CategorizationException {
        put(keywordRules, keyword, category);
    }

    /**
     * Adds or replaces a store rule and saves the file.
     *
     * @param store    store name fragment (case-insensitive)
     * @param category category name
     * @throws CategorizationException if the input is blank or saving fails
     */
    public void addStoreRule(String store, String category) throws CategorizationException {
        put(storeRules, store, category);
    }

    private void put(Map<String, String> rules, String key, String category) throws CategorizationException {
        if (key == null || key.isBlank() || category == null || category.isBlank()) {
            throw new CategorizationException("Rule key and category must not be empty");
        }
        rules.put(normalize(key), category.trim());
        save();
    }

    /**
     * Returns the keyword rules.
     *
     * @return read-only keyword to category map
     */
    public Map<String, String> getKeywordRules() {
        return Collections.unmodifiableMap(keywordRules);
    }

    /**
     * Returns the store rules.
     *
     * @return read-only store to category map
     */
    public Map<String, String> getStoreRules() {
        return Collections.unmodifiableMap(storeRules);
    }

    private static String normalize(String s) {
        return s.trim().toLowerCase(Locale.ROOT).replaceAll("\\s+", " ");
    }
}
