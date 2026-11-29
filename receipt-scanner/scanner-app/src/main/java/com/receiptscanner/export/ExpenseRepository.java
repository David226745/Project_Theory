package com.receiptscanner.export;

import com.receiptscanner.exception.ExportException;
import com.receiptscanner.model.Receipt;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;
import java.util.Optional;

/**
 * Keeps the user's expenses in memory and persists them to a storage file
 * (JSON by default) after every change, so data survives restarts.
 */
public class ExpenseRepository {

    private final List<Receipt> receipts = new ArrayList<>();
    private final Path storageFile;
    private final ExpenseExporter storageFormat;

    /**
     * Creates the repository and loads the storage file if it exists.
     *
     * @param storageFile   file used to persist expenses
     * @param storageFormat format of that file
     * @throws ExportException if an existing file cannot be read
     */
    public ExpenseRepository(Path storageFile, ExpenseExporter storageFormat) throws ExportException {
        this.storageFile = storageFile;
        this.storageFormat = storageFormat;
        if (Files.exists(storageFile)) {
            receipts.addAll(storageFormat.load(storageFile));
        }
    }

    /**
     * Returns all receipts sorted by date.
     *
     * @return read-only list
     */
    public List<Receipt> findAll() {
        List<Receipt> copy = new ArrayList<>(receipts);
        copy.sort(Comparator.comparing(Receipt::getPurchaseDate, Comparator.nullsLast(Comparator.naturalOrder())));
        return Collections.unmodifiableList(copy);
    }

    /**
     * Finds a receipt by full id or by id prefix (as shown in lists).
     *
     * @param idOrPrefix id or prefix
     * @return the receipt, if exactly one matches
     */
    public Optional<Receipt> findById(String idOrPrefix) {
        if (idOrPrefix == null || idOrPrefix.isBlank()) {
            return Optional.empty();
        }
        List<Receipt> matches = receipts.stream().filter(r -> r.getId().startsWith(idOrPrefix.trim())).toList();
        return matches.size() == 1 ? Optional.of(matches.get(0)) : Optional.empty();
    }

    /**
     * Adds or replaces (same id) a receipt and saves.
     *
     * @param receipt the receipt
     * @throws ExportException if saving fails
     */
    public void save(Receipt receipt) throws ExportException {
        receipts.removeIf(r -> r.getId().equals(receipt.getId()));
        receipts.add(receipt);
        flush();
    }

    /**
     * Adds receipts that are not stored yet (by id) and saves.
     *
     * @param imported receipts to merge
     * @return number of receipts actually added
     * @throws ExportException if saving fails
     */
    public int merge(List<Receipt> imported) throws ExportException {
        int added = 0;
        for (Receipt r : imported) {
            if (receipts.stream().noneMatch(x -> x.getId().equals(r.getId()))) {
                receipts.add(r);
                added++;
            }
        }
        flush();
        return added;
    }

    /**
     * Deletes a receipt and saves.
     *
     * @param receipt the receipt to delete
     * @return {@code true} if it was stored
     * @throws ExportException if saving fails
     */
    public boolean delete(Receipt receipt) throws ExportException {
        boolean removed = receipts.remove(receipt);
        flush();
        return removed;
    }

    /**
     * Writes all receipts to the storage file.
     *
     * @throws ExportException if writing fails
     */
    public void flush() throws ExportException {
        storageFormat.export(receipts, storageFile);
    }

    /**
     * Returns the storage file.
     *
     * @return storage file path
     */
    public Path getStorageFile() {
        return storageFile;
    }
}
