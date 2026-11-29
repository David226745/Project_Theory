# Receipt Scanner (OOP-1 project)

A Java 17 console app that scans receipts (OCR), extracts and lets you correct the fields, categorizes
items, converts everything into one reference currency, exports to JSON/CSV/XML and shows spending
reports. An optional Spring Boot + MongoDB REST API stores receipts and caches exchange rates.

```
receipt-scanner/
├── pom.xml                 aggregator (both modules)
├── scanner-app/            Stage 1 (core) + Stage 2 (multi-currency) console app
│   ├── config.properties
│   ├── samples/            3 receipt fixtures (.txt) + rendered .png images
│   └── src/main/java/com/receiptscanner/
│       ├── cli/            menu, validated input, receipt review screen
│       ├── ocr/            OcrEngine, Tess4JOcrEngine, PlainTextOcrEngine
│       ├── parsing/        ReceiptParser, 2 regex layouts, ParserSelector
│       ├── categorization/ CategorizationStrategy (keyword, store), learned rules file
│       ├── currency/       CurrencyDetector, ExchangeRateProvider (Frankfurter, open.er-api, LBP table), cache
│       ├── export/         ExpenseExporter (JSON, CSV, XML), ExpenseRepository
│       ├── report/         per category / store / month over a date range
│       ├── model/          Receipt, LineItem, ExchangeRate, CurrencyCode, DateRange
│       ├── exception/      checked exception hierarchy
│       └── util/           amount parsing, Jackson mappers
└── receipt-api/            Stage 3: Spring Boot + MongoDB REST API
```

## Setup

### 1. JDK 17 and Maven
Install a JDK 17 (e.g. Microsoft OpenJDK 17 or Temurin 17) and Apache Maven 3.9+, then check:
```powershell
java -version
```
```powershell
mvn -v
```

### 2. Tesseract (only needed for images; `.txt` receipts work without it)
1. Install Tesseract for Windows (UB Mannheim build: https://github.com/UB-Mannheim/tesseract/wiki).
   The default location is `C:\Program Files\Tesseract-OCR`.
2. Make sure `tessdata\eng.traineddata` exists there (add `fra.traineddata`, `ara.traineddata` if you need them).
3. Point the app at the **tessdata folder**, either in `scanner-app/config.properties`:
   ```
   ocr.tessdata=C:/Program Files/Tesseract-OCR/tessdata
   ocr.language=eng
   ```
   or with the `TESSDATA_PREFIX` environment variable (used when `ocr.tessdata` is empty).

Tess4J ships the native Tesseract DLLs for 64-bit Windows, so only the `tessdata` files are required.

### 3. MongoDB (only for Stage 3)
Install MongoDB Community Server (https://www.mongodb.com/try/download/community) and run it on the
default port, or use Docker:
```powershell
docker run -d --name receipt-mongo -p 27017:27017 mongo:7
```
The connection string is in `receipt-api/src/main/resources/application.properties`
(`mongodb://localhost:27017/receiptscanner`).

## Build and run

Build everything (and run the parser tests):
```powershell
mvn clean package
```

### Console app (Stages 1 and 2)
Run it from the `scanner-app` folder so it finds `config.properties` and `samples/`:
```powershell
cd scanner-app; mvn exec:java
```
or with the fat jar:
```powershell
cd scanner-app; java -jar target/scanner-app-1.0.0-jar-with-dependencies.jar
```

Try it out: choose **1**, enter `samples/receipt_spinneys_lbp.txt` (or the `.png` version to use Tesseract),
review the fields, press **0** to accept, and answer the prompt for any unknown item. Then open **8 Reports**.
Data is saved in `scanner-app/data/` (`expenses.json`, `category-rules.properties`).

If the API is not running, the app prints one notice and fetches rates straight from the web.
Set `api.enabled=false` to turn the cache off.

### REST API (Stage 3)
```powershell
cd receipt-api; mvn spring-boot:run
```

| Method | Path | Description |
|---|---|---|
| POST | `/receipts` | create (validated) |
| GET | `/receipts` | list |
| GET | `/receipts/{id}` | get one (404 if missing) |
| PUT | `/receipts/{id}` | replace |
| DELETE | `/receipts/{id}` | delete one |
| DELETE | `/receipts?before=2024-01-01` | delete receipts purchased before a date |
| POST/GET/PUT/DELETE | `/rates`, `/rates/{id}`, `/rates?before=` | same for exchange rates |
| GET | `/rates?base=USD&target=EUR&date=2025-03-14` | cache lookup used by the console app |

Example:
```powershell
Invoke-RestMethod -Method Post -Uri http://localhost:8080/receipts -ContentType 'application/json' -Body '{"storeName":"Spinneys","purchaseDate":"2024-09-05","totalAmount":984570,"currency":"LBP","category":"Groceries","items":[{"name":"Labneh","quantity":1,"unitPrice":310000}]}'
```

## How it works

**OCR**: `OcrEngineSelector` picks an `OcrEngine` by file type: `Tess4JOcrEngine` for images and PDFs,
`PlainTextOcrEngine` for `.txt`. Both extend `AbstractFileOcrEngine`, which checks the file first.

**Parsing**: `AbstractRegexReceiptParser` (template method) finds the date, VAT, total and currency;
subclasses handle the layout-specific parts:
- `ItemizedLayoutParser`: `Whole Milk 1L   2 x 1.15   2.30`, store on the first line.
- `ColumnarLayoutParser`: a `QTY ITEM PRICE AMOUNT` table and a `Store:` line.

`ParserSelector` scores each parser on the text and uses the best one. Amounts such as
`1,234.56`, `1.234,56` and `150,000` are all understood.

**Categorization**: `ItemCategorizer` asks `KeywordCategorizationStrategy`, then
`StoreNameCategorizationStrategy`. If neither knows the item, the CLI asks for a category and saves a
keyword or store rule to `data/category-rules.properties`, so the item is recognized next time.

**Multi-currency (Option A)**:
- `CurrencyDetector` scores markers such as `$`, `€`, `£`, `L.L.`, `LBP`, `USD` and `EUR`.
- `CurrencyConverter` → `CachingRateProvider` (checks memory, then the `/rates` API, and stores new rates
  with their source URL) → `ChainedRateProvider`:
  1. `FrankfurterRateProvider`: historical ECB rate for the receipt's date. It has no LBP.
  2. `OpenErApiRateProvider`: open.er-api.com, which covers LBP. The free tier only gives the latest rate.
  3. `LbpOfficialRateProvider`: offline fallback with the official USD/LBP rate on that date
     (1,507.5 → 15,000 from Feb 2023 → 89,500 from Feb 2024).
- Pairs with no direct rate (e.g. LBP→EUR) are converted through USD.
- Reports convert each receipt at the rate of its own purchase date into the reference currency you choose
  (menu option 10).

**Export**: `ExpenseExporter` with `JsonExpenseExporter` (Jackson), `CsvExpenseExporter` (OpenCSV, one row
per item) and `XmlExpenseExporter` (Jackson XML). Exports can be imported back with menu option 7.

## OOP summary
- **Interfaces**: `OcrEngine`, `ReceiptParser`, `CategorizationStrategy`, `ExpenseExporter`,
  `ExchangeRateProvider`, `RateCache`, `ReportGenerator`, `Validatable`, `UnknownCategoryHandler`.
- **Abstract classes / template method**: `BaseEntity`, `AbstractFileOcrEngine`, `AbstractRegexReceiptParser`,
  `AbstractRuleBasedStrategy`, `AbstractFileExporter`, `AbstractHttpRateProvider`,
  `AbstractGroupingReportGenerator`, `AbstractCrudController` (API).
- **Polymorphism**: selectors and registries work only through interfaces. The decorator
  (`CachingRateProvider`), composite (`ChainedRateProvider`) and null object (`NoOpRateCache`) patterns are used.
- **Encapsulation**: private fields, read-only item lists, validation in `validate()` and in every console prompt.
- **Error handling**: checked `ReceiptScannerException` hierarchy, reported by the menu loop without crashing.
  The API returns JSON errors with 400/404/409 status codes.
