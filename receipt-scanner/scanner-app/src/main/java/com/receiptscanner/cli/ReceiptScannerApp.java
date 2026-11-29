package com.receiptscanner.cli;

import com.receiptscanner.categorization.CategoryRuleRepository;
import com.receiptscanner.categorization.ItemCategorizer;
import com.receiptscanner.categorization.KeywordCategorizationStrategy;
import com.receiptscanner.categorization.StoreNameCategorizationStrategy;
import com.receiptscanner.categorization.UnknownCategoryHandler;
import com.receiptscanner.currency.CachingRateProvider;
import com.receiptscanner.currency.ChainedRateProvider;
import com.receiptscanner.currency.CurrencyConverter;
import com.receiptscanner.currency.CurrencyDetector;
import com.receiptscanner.currency.FrankfurterRateProvider;
import com.receiptscanner.currency.LbpOfficialRateProvider;
import com.receiptscanner.currency.NoOpRateCache;
import com.receiptscanner.currency.OpenErApiRateProvider;
import com.receiptscanner.currency.RateCache;
import com.receiptscanner.currency.RestApiRateCache;
import com.receiptscanner.exception.ReceiptScannerException;
import com.receiptscanner.exception.ValidationException;
import com.receiptscanner.export.CsvExpenseExporter;
import com.receiptscanner.export.ExpenseExporter;
import com.receiptscanner.export.ExpenseRepository;
import com.receiptscanner.export.ExporterRegistry;
import com.receiptscanner.export.JsonExpenseExporter;
import com.receiptscanner.export.XmlExpenseExporter;
import com.receiptscanner.model.CurrencyCode;
import com.receiptscanner.model.DateRange;
import com.receiptscanner.model.LineItem;
import com.receiptscanner.model.Receipt;
import com.receiptscanner.ocr.OcrEngine;
import com.receiptscanner.ocr.OcrEngineSelector;
import com.receiptscanner.ocr.PlainTextOcrEngine;
import com.receiptscanner.ocr.Tess4JOcrEngine;
import com.receiptscanner.parsing.ColumnarLayoutParser;
import com.receiptscanner.parsing.ItemizedLayoutParser;
import com.receiptscanner.parsing.ParserSelector;
import com.receiptscanner.parsing.ReceiptParser;
import com.receiptscanner.report.CategoryReportGenerator;
import com.receiptscanner.report.MonthlyReportGenerator;
import com.receiptscanner.report.ReportGenerator;
import com.receiptscanner.report.StoreReportGenerator;

import java.io.PrintStream;
import java.math.BigDecimal;
import java.nio.file.Path;
import java.time.LocalDate;
import java.util.List;
import java.util.Optional;

/**
 * Entry point and main menu of the console application. Wires all
 * components together (manual dependency injection) and runs the menu loop.
 */
public class ReceiptScannerApp {

    private final ConsoleInput input;
    private final PrintStream out;
    private final OcrEngineSelector ocr;
    private final ParserSelector parsers;
    private final ItemCategorizer categorizer;
    private final ExpenseRepository repository;
    private final ExporterRegistry exporters;
    private final CurrencyConverter converter;
    private final List<ReportGenerator> reports;
    private final ReceiptEditor editor;
    private CurrencyCode referenceCurrency;

    /**
     * Builds the application from a configuration.
     *
     * @param config settings
     * @param input  console input
     * @param out    console output
     * @throws ReceiptScannerException if stored data or rules cannot be loaded
     */
    public ReceiptScannerApp(AppConfig config, ConsoleInput input, PrintStream out) throws ReceiptScannerException {
        this.input = input;
        this.out = out;
        this.referenceCurrency = config.referenceCurrency();

        List<OcrEngine> engines = List.of(new PlainTextOcrEngine(),
                new Tess4JOcrEngine(config.tessdataPath(), config.ocrLanguage()));
        this.ocr = new OcrEngineSelector(engines);

        CurrencyDetector detector = new CurrencyDetector();
        List<ReceiptParser> parserList = List.of(
                new ItemizedLayoutParser(detector, config.defaultReceiptCurrency()),
                new ColumnarLayoutParser(detector, config.defaultReceiptCurrency()));
        this.parsers = new ParserSelector(parserList);

        Path dataDir = config.dataDir();
        CategoryRuleRepository rules = new CategoryRuleRepository(dataDir.resolve("category-rules.properties"));
        this.categorizer = new ItemCategorizer(List.of(
                new KeywordCategorizationStrategy(rules),
                new StoreNameCategorizationStrategy(rules)), rules);

        JsonExpenseExporter json = new JsonExpenseExporter();
        List<ExpenseExporter> exporterList = List.of(json, new CsvExpenseExporter(), new XmlExpenseExporter());
        this.exporters = new ExporterRegistry(exporterList);
        this.repository = new ExpenseRepository(dataDir.resolve("expenses.json"), json);

        RateCache cache = config.apiCacheEnabled() ? new RestApiRateCache(config.apiBaseUrl()) : new NoOpRateCache();
        ChainedRateProvider chain = new ChainedRateProvider(List.of(
                new FrankfurterRateProvider(config.frankfurterUrl()),
                new OpenErApiRateProvider(config.openErApiUrl()),
                new LbpOfficialRateProvider()));
        this.converter = new CurrencyConverter(new CachingRateProvider(chain, cache));

        this.reports = List.of(
                new CategoryReportGenerator(converter),
                new StoreReportGenerator(converter),
                new MonthlyReportGenerator(converter));
        this.editor = new ReceiptEditor(input, out);
    }

    /**
     * Starts the application.
     *
     * @param args optional: path to a config file (default {@code config.properties})
     */
    public static void main(String[] args) {
        Path configFile = Path.of(args.length > 0 ? args[0] : "config.properties");
        ConsoleInput input = new ConsoleInput(System.in, System.out);
        try {
            new ReceiptScannerApp(AppConfig.load(configFile), input, System.out).run();
        } catch (ReceiptScannerException e) {
            System.err.println("Startup failed: " + e.getMessage());
            System.exit(1);
        }
    }

    /** Runs the menu loop until the user exits or input ends. */
    public void run() {
        List<MenuOption> menu = List.of(
                new MenuOption("1", "Scan a receipt (image or .txt)", this::scanReceipt),
                new MenuOption("2", "List saved receipts", this::listReceipts),
                new MenuOption("3", "Review / correct a receipt", this::reviewReceipt),
                new MenuOption("4", "Categorize items of a receipt", this::categorizeReceipt),
                new MenuOption("5", "Delete a receipt", this::deleteReceipt),
                new MenuOption("6", "Export expenses (JSON / CSV / XML)", this::exportExpenses),
                new MenuOption("7", "Import expenses from file", this::importExpenses),
                new MenuOption("8", "Reports", this::showReports),
                new MenuOption("9", "Convert an amount", this::convertAmount),
                new MenuOption("10", "Set reference currency", this::setReferenceCurrency),
                new MenuOption("0", "Exit", () -> { }));

        out.println("=== Receipt Scanner ===");
        out.println("Data folder: " + repository.getStorageFile().toAbsolutePath().getParent());
        try {
            while (true) {
                out.println("\nReference currency: " + referenceCurrency + "   |   " + repository.findAll().size() + " receipts saved");
                menu.forEach(o -> out.printf(" %2s) %s%n", o.key(), o.label()));
                String choice = input.line("Choose: ");
                if (choice.equals("0")) {
                    out.println("Goodbye.");
                    return;
                }
                Optional<MenuOption> option = menu.stream().filter(o -> o.key().equals(choice)).findFirst();
                if (option.isEmpty()) {
                    out.println("Unknown option: " + choice);
                    continue;
                }
                try {
                    option.get().action().run();
                } catch (ReceiptScannerException e) {
                    out.println("Error: " + e.getMessage());
                } catch (ConsoleInput.EndOfInputException e) {
                    throw e;
                } catch (Exception e) {
                    out.println("Unexpected error: " + e);
                }
            }
        } catch (ConsoleInput.EndOfInputException e) {
            out.println("\nInput closed, exiting.");
        }
    }

    private void scanReceipt() throws ReceiptScannerException {
        Path file = input.path("Receipt file path: ");
        OcrEngine engine = ocr.select(file);
        out.println("Reading with " + engine.getName() + "...");
        String text = engine.extractText(file);
        ReceiptParser parser = parsers.select(text);
        out.println("Detected layout: " + parser.getName());
        Receipt receipt = parser.parse(text);
        receipt.setSourceFile(file.toAbsolutePath().toString());

        if (!editor.review(receipt)) {
            out.println("Receipt discarded.");
            return;
        }
        int left = categorizer.categorize(receipt, false, this::askCategory);
        repository.save(receipt);
        out.println("Saved " + receipt.shortId() + (left > 0 ? " (" + left + " items left uncategorized)" : "") + ".");
    }

    private void listReceipts() {
        List<Receipt> all = repository.findAll();
        if (all.isEmpty()) {
            out.println("No receipts yet. Use option 1 to scan one.");
            return;
        }
        all.forEach(r -> out.println(" " + r));
    }

    private Receipt chooseReceipt() throws ValidationException {
        listReceipts();
        if (repository.findAll().isEmpty()) {
            throw new ValidationException("There are no receipts.");
        }
        String id = input.line("Receipt id (first characters are enough): ");
        return repository.findById(id)
                .orElseThrow(() -> new ValidationException("No single receipt matches '" + id + "'"));
    }

    private void reviewReceipt() throws ReceiptScannerException {
        Receipt r = chooseReceipt();
        if (editor.review(r)) {
            repository.save(r);
            out.println("Saved.");
        } else {
            out.println("Changes kept in memory only; reload by restarting.");
        }
    }

    private void categorizeReceipt() throws ReceiptScannerException {
        Receipt r = chooseReceipt();
        boolean overwrite = input.yesNo("Re-categorize items that already have a category?", false);
        if (overwrite && input.yesNo("Set every item manually?", false)) {
            for (LineItem item : r.getItems()) {
                item.setCategory(input.text("Category for '" + item.getName() + "'", item.getCategory()));
            }
        } else {
            int left = categorizer.categorize(r, overwrite, this::askCategory);
            out.println(left == 0 ? "All items categorized." : left + " items left uncategorized.");
        }
        repository.save(r);
        editor.print(r);
    }

    /** Asks the user for the category of an unknown item and which rule to remember. */
    private Optional<UnknownCategoryHandler.CategoryDecision> askCategory(LineItem item, Receipt receipt) {
        out.println("\nUnknown item: '" + item.getName() + "' from " + receipt.getStoreName());
        String category = input.line("  Category (Enter to skip): ");
        if (category.isEmpty()) {
            return Optional.empty();
        }
        out.println("  Remember this as:  1) keyword rule   2) store rule (all items from this store)   3) don't remember");
        int kind = input.integer("  Choice", 1, 3, 1);
        return switch (kind) {
            case 1 -> {
                String keyword = input.text("  Keyword to match in item names", item.getName().toLowerCase());
                yield Optional.of(new UnknownCategoryHandler.CategoryDecision(category, keyword, false));
            }
            case 2 -> Optional.of(new UnknownCategoryHandler.CategoryDecision(category,
                    input.text("  Store name fragment", receipt.getStoreName()), true));
            default -> Optional.of(new UnknownCategoryHandler.CategoryDecision(category, null, false));
        };
    }

    private void deleteReceipt() throws ReceiptScannerException {
        Receipt r = chooseReceipt();
        if (input.yesNo("Delete " + r.getStoreName() + " " + r.getPurchaseDate() + "?", false)) {
            repository.delete(r);
            out.println("Deleted.");
        }
    }

    private void exportExpenses() throws ReceiptScannerException {
        List<ExpenseExporter> list = exporters.all();
        for (int i = 0; i < list.size(); i++) {
            out.printf(" %d) %s%n", i + 1, list.get(i).getFormatName());
        }
        ExpenseExporter exporter = list.get(input.integer("Format", 1, list.size(), 1) - 1);
        String def = "export/expenses." + exporter.getFileExtension();
        String target = input.line("Output file [" + def + "]: ");
        Path file = Path.of(target.isEmpty() ? def : target);
        exporter.export(repository.findAll(), file);
        out.println("Exported " + repository.findAll().size() + " receipts to " + file.toAbsolutePath());
    }

    private void importExpenses() throws ReceiptScannerException {
        Path file = input.path("File to import (.json, .csv or .xml): ");
        List<Receipt> loaded = exporters.forFile(file).load(file);
        int added = repository.merge(loaded);
        out.println("Loaded " + loaded.size() + " receipts, " + added + " new.");
    }

    private void showReports() throws ValidationException {
        LocalDate first = repository.findAll().stream().map(Receipt::getPurchaseDate)
                .filter(d -> d != null).findFirst().orElse(LocalDate.now().withDayOfYear(1));
        LocalDate start = input.date("From", first);
        LocalDate end = input.date("To", LocalDate.now());
        DateRange range = DateRange.of(start, end);
        out.println(" 0) All reports");
        for (int i = 0; i < reports.size(); i++) {
            out.printf(" %d) %s%n", i + 1, reports.get(i).getTitle());
        }
        int choice = input.integer("Report", 0, reports.size(), 0);
        out.println("Converting to " + referenceCurrency + " (rates: cache first, then web)...");
        List<ReportGenerator> selected = choice == 0 ? reports : List.of(reports.get(choice - 1));
        for (ReportGenerator g : selected) {
            out.print(g.generate(repository.findAll(), range, referenceCurrency).format());
        }
    }

    private void convertAmount() throws ReceiptScannerException {
        BigDecimal amount = input.amount("Amount", null);
        CurrencyCode from = input.currency("From", null);
        CurrencyCode to = input.currency("To", referenceCurrency);
        LocalDate date = input.date("Rate date", LocalDate.now());
        BigDecimal rate = converter.rate(from, to, date);
        out.printf("%s %s = %s %s  (rate %s on %s)%n", amount.toPlainString(), from,
                converter.convert(amount, from, to, date).toPlainString(), to, rate.toPlainString(), date);
    }

    private void setReferenceCurrency() {
        referenceCurrency = input.currency("Reference currency", referenceCurrency);
        out.println("Reports will be shown in " + referenceCurrency + ".");
    }
}
