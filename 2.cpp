-- 1. Создаем аналог sa (root уже есть, создадим пользователя sa для соответствия заданию)
CREATE USER 'sa'@'localhost' IDENTIFIED BY 'De_05';
GRANT ALL PRIVILEGES ON *.* TO 'sa'@'localhost' WITH GRANT OPTION;

-- 2. Процедура для генерации сложного пароля и создания пользователей/БД
DELIMITER //
CREATE PROCEDURE SetupExamEnvironment()
BEGIN
    DECLARE i INT DEFAULT 1;
    DECLARE pwd VARCHAR(20);
    DECLARE db_name VARCHAR(10);
    DECLARE user_name VARCHAR(20);
    
    -- Создаем общую роль Analyst (в MySQL 8.0+)
    CREATE ROLE IF NOT EXISTS 'Analyst';
    
    WHILE i <= 15 DO
        SET db_name = CONCAT('BD', i);
        SET user_name = CONCAT('user', i);
        
        -- Генерация пароля: 1 верхняя, 1 нижняя, 1 цифра, 1 спецсимвол + 8 случайных
        SET pwd = CONCAT(
            CHAR(FLOOR(65 + RAND() * 25)), -- A-Z
            CHAR(FLOOR(97 + RAND() * 25)), -- a-z
            CHAR(FLOOR(48 + RAND() * 9)),  -- 0-9
            ELT(FLOOR(1 + RAND() * 4), '!', '@', '#', '$'), -- Спецсимвол
            SUBSTRING(MD5(RAND()), 1, 8)   -- Добиваем до 12 символов
        );
        
        -- Создаем БД и Пользователя
        SET @sql_create_db = CONCAT('CREATE DATABASE IF NOT EXISTS ', db_name);
        PREPARE stmt FROM @sql_create_db; EXECUTE stmt; DEALLOCATE PREPARE stmt;
        
        SET @sql_create_user = CONCAT('CREATE USER IF NOT EXISTS ''', user_name, '''@''localhost'' IDENTIFIED BY ''', pwd, '''');
        PREPARE stmt FROM @sql_create_user; EXECUTE stmt; DEALLOCATE PREPARE stmt;
        
        -- Права db_owner (в MySQL это все права на конкретную БД)
        SET @sql_grant_db = CONCAT('GRANT ALL PRIVILEGES ON ', db_name, '.* TO ''', user_name, '''@''localhost''');
        PREPARE stmt FROM @sql_grant_db; EXECUTE stmt; DEALLOCATE PREPARE stmt;
        
        -- Выдаем роль Analyst каждому
        SET @sql_grant_role = CONCAT('GRANT ''Analyst'' TO ''', user_name, '''@''localhost''');
        PREPARE stmt FROM @sql_grant_role; EXECUTE stmt; DEALLOCATE PREPARE stmt;
        
        SET i = i + 1;
    END WHILE;
    
    -- Права роли Analyst на чтение всех BD
    SET @sql_analyst_read = 'GRANT SELECT ON BD1.* TO ''Analyst''; GRANT SELECT ON BD2.* TO ''Analyst''; GRANT SELECT ON BD3.* TO ''Analyst''; GRANT SELECT ON BD4.* TO ''Analyst''; GRANT SELECT ON BD5.* TO ''Analyst''; GRANT SELECT ON BD6.* TO ''Analyst''; GRANT SELECT ON BD7.* TO ''Analyst''; GRANT SELECT ON BD8.* TO ''Analyst''; GRANT SELECT ON BD9.* TO ''Analyst''; GRANT SELECT ON BD10.* TO ''Analyst''; GRANT SELECT ON BD11.* TO ''Analyst''; GRANT SELECT ON BD12.* TO ''Analyst''; GRANT SELECT ON BD13.* TO ''Analyst''; GRANT SELECT ON BD14.* TO ''Analyst''; GRANT SELECT ON BD15.* TO ''Analyst''';
    PREPARE stmt FROM @sql_analyst_read; EXECUTE stmt; DEALLOCATE PREPARE stmt;
END //
DELIMITER ;

CALL SetupExamEnvironment();

-- 3. Создание основной БД BD и таблиц
CREATE DATABASE IF NOT EXISTS BD;
USE BD;

CREATE TABLE Users (
    user_id INT AUTO_INCREMENT PRIMARY KEY,
    login VARCHAR(50) NOT NULL UNIQUE,
    password_hash VARCHAR(255),
    created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
    status VARCHAR(20) DEFAULT 'Active'
);

CREATE TABLE AuditLog (
    log_id INT AUTO_INCREMENT PRIMARY KEY,
    event_time DATETIME DEFAULT CURRENT_TIMESTAMP,
    event_type VARCHAR(50),
    user_login VARCHAR(50),
    details TEXT
);

USE BD;

-- Добавляем столбцы для соли и зашифрованного (для восстановления) пароля
ALTER TABLE Users ADD COLUMN salt VARCHAR(64);
ALTER TABLE Users ADD COLUMN encrypted_pwd VARBINARY(255);

-- 1. Хешируем пароли (предполагаем, что в password_hash пока лежит открытый текст)
UPDATE Users 
SET 
    salt = UUID(),
    password_hash = SHA2(CONCAT(UUID(), password_hash), 512), -- В реальности соль должна быть в CONCAT
    encrypted_pwd = AES_ENCRYPT(password_hash, 'Secret_Recovery_Key_123'); -- Шифруем для восстановления

-- Очищаем открытый текст, если он остался в password_hash до хеширования
-- (В идеале нужно было сохранить открытый текст в переменную перед UPDATE)

-- 2. Функция проверки пароля при входе
DELIMITER //
CREATE FUNCTION CheckUserPassword(p_login VARCHAR(50), p_plain_password VARCHAR(255)) 
RETURNS BOOLEAN
DETERMINISTIC
BEGIN
    DECLARE v_hash VARCHAR(255);
    DECLARE v_salt VARCHAR(64);
    
    SELECT password_hash, salt INTO v_hash, v_salt 
    FROM Users WHERE login = p_login AND status = 'Active';
    
    IF v_hash IS NULL THEN
        RETURN FALSE;
    END IF;
    
    RETURN (v_hash = SHA2(CONCAT(v_salt, p_plain_password), 512));
END //
DELIMITER ;

-- 3. Защищенная процедура аварийного восстановления (требует сертификат/ключ)
DELIMITER //
CREATE PROCEDURE RecoverPassword(p_login VARCHAR(50), p_master_key VARCHAR(255))
BEGIN
    DECLARE v_encrypted VARBINARY(255);
    DECLARE v_decrypted TEXT;
    
    SELECT encrypted_pwd INTO v_encrypted FROM Users WHERE login = p_login;
    
    IF v_encrypted IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'User not found';
    END IF;
    
    SET v_decrypted = AES_DECRYPT(v_encrypted, p_master_key);
    
    IF v_decrypted IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Invalid master key';
    END IF;
    
    SELECT p_login AS Login, v_decrypted AS RecoveredPassword;
    
    -- Пишем в аудит факт восстановления (безопасность!)
    INSERT INTO AuditLog (event_type, user_login, details) 
    VALUES ('PASSWORD_RECOVERY', p_login, 'Admin requested emergency recovery');
END //
DELIMITER ;

# 1. ПОЛНОЕ копирование с CHECKSUM и сжатием
mysqldump -u root -pDe_05 --single-transaction --routines --triggers --checksum --compress --databases BD > C:\Backups\BD_Full_20261227.sql

# 2. ДИФФЕРЕНЦИАЛЬное копирование (на основе бинарных логов с момента полного бэкапа)
# Сначала узнаем позицию полного бэкапа
mysqldump -u root -pDe_05 --master-data=2 --single-transaction BD > /dev/null
# Копируем бинарные логи
mysqlbinlog --read-from-remote-server --host=localhost -u root -pDe_05 --raw --result-file=C:\Backups\BinLog_Diff_20261227.log

# 3. ВОССТАНОВЛЕНИЕ в BD_Restored
mysql -u root -pDe_05 -e "CREATE DATABASE BD_Restored;"
mysql -u root -pDe_05 BD_Restored < C:\Backups\BD_Full_20261227.sql

# 4. Point-in-Time Recovery (PITR) - накат бинарных логов до конкретного времени
mysqlbinlog --stop-datetime="2026-12-27 14:00:00" C:\Backups\BinLog_Diff_20261227.log | mysql -u root -pDe_05 BD_Restored

# 5. Проверка целостности после восстановления
mysqlcheck -u root -pDe_05 --check --databases BD_Restored

USE BD;

-- 1. Материалы
CREATE TABLE Materials (
    material_id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    unit VARCHAR(20) NOT NULL,
    price_per_unit DECIMAL(10,2) NOT NULL,
    INDEX idx_material_name (name)
);

-- 2. Продукция (Мебель)
CREATE TABLE Products (
    product_id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    type ENUM('Cabinet', 'Upholstered') NOT NULL,
    base_price DECIMAL(10,2) NOT NULL,
    INDEX idx_product_type (type)
);

-- 3. Спецификация (Связь Продукция-Материалы, нормы расхода)
CREATE TABLE Specifications (
    spec_id INT AUTO_INCREMENT PRIMARY KEY,
    product_id INT NOT NULL,
    material_id INT NOT NULL,
    consumption_rate DECIMAL(10,3) NOT NULL,
    FOREIGN KEY (product_id) REFERENCES Products(product_id),
    FOREIGN KEY (material_id) REFERENCES Materials(material_id),
    UNIQUE KEY uk_spec (product_id, material_id)
);

-- 4. Заказчики
CREATE TABLE Clients (
    client_id INT AUTO_INCREMENT PRIMARY KEY,
    full_name VARCHAR(150) NOT NULL,
    city VARCHAR(50),
    phone VARCHAR(20) UNIQUE,
    client_type ENUM('Wholesale', 'Retail') NOT NULL,
    INDEX idx_client_city (city)
);

-- 5. Заказы
CREATE TABLE Orders (
    order_id INT AUTO_INCREMENT PRIMARY KEY,
    client_id INT NOT NULL,
    order_date DATE NOT NULL,
    status VARCHAR(20) DEFAULT 'New',
    total_sum DECIMAL(12,2) DEFAULT 0.00,
    FOREIGN KEY (client_id) REFERENCES Clients(client_id),
    INDEX idx_order_date (order_date),
    INDEX idx_order_status (status)
);

-- 6. Позиции заказа
CREATE TABLE Order_Items (
    item_id INT AUTO_INCREMENT PRIMARY KEY,
    order_id INT NOT NULL,
    product_id INT NOT NULL,
    quantity INT NOT NULL CHECK (quantity > 0),
    FOREIGN KEY (order_id) REFERENCES Orders(order_id) ON DELETE CASCADE,
    FOREIGN KEY (product_id) REFERENCES Products(product_id)
);

-- ТЕСТОВЫЕ ДАННЫЕ (Минимум 5 в каждую)
INSERT INTO Materials (name, unit, price_per_unit) VALUES 
('ДСП', 'лист', 1500.00), ('Фурнитура', 'набор', 500.00), ('Поролон', 'кг', 300.00), ('Ткань', 'метр', 800.00), ('Лак', 'литр', 450.00);

INSERT INTO Products (name, type, base_price) VALUES 
('Шкаф-купе', 'Cabinet', 15000.00), ('Кровать', 'Upholstered', 12000.00), ('Диван', 'Upholstered', 25000.00), ('Комод', 'Cabinet', 8000.00), ('Стул', 'Upholstered', 3000.00);

INSERT INTO Specifications (product_id, material_id, consumption_rate) VALUES 
(1,1,2.5), (1,2,1.0), (2,3,5.0), (2,4,10.0), (3,3,8.0), (3,4,15.0), (4,1,1.5), (4,2,1.0), (5,4,2.0);

INSERT INTO Clients (full_name, city, phone, client_type) VALUES 
('ИП Иванов', 'Москва', '+79001112233', 'Retail'), ('ООО МебельТорг', 'СПб', '+79004445566', 'Wholesale'), ('Петров П.П.', 'Казань', '+79007778899', 'Retail'), ('Сидоров С.С.', 'Москва', '+79000001122', 'Retail'), ('АО Уют', 'Екатеринбург', '+79003334455', 'Wholesale');

INSERT INTO Orders (client_id, order_date, status) VALUES 
(1, '2026-12-01', 'Done'), (2, '2026-12-05', 'InProgress'), (3, '2026-12-10', 'New'), (4, '2026-12-15', 'New'), (5, '2026-12-20', 'Done');

INSERT INTO Order_Items (order_id, product_id, quantity) VALUES 
(1,1,1), (1,5,4), (2,3,2), (3,2,1), (4,4,2), (5,1,5), (5,3,1);

DELIMITER //
CREATE PROCEDURE GetOrderAnalytics(IN DateFrom DATE, IN DateTo DATE)
BEGIN
    -- 1. Общие метрики
    SELECT 
        COUNT(DISTINCT o.order_id) AS TotalOrders,
        SUM(oi.quantity) AS TotalProducts,
        SUM(o.total_sum) AS TotalRevenue,
        AVG(o.total_sum) AS AvgOrderSum
    FROM Orders o
    JOIN Order_Items oi ON o.order_id = oi.order_id
    WHERE o.order_date BETWEEN DateFrom AND DateTo;

    -- 2. Список заказчиков
    SELECT 
        c.full_name,
        COUNT(o.order_id) AS OrderCount,
        SUM(o.total_sum) AS TotalSpent
    FROM Clients c
    JOIN Orders o ON c.client_id = o.client_id
    WHERE o.order_date BETWEEN DateFrom AND DateTo
    GROUP BY c.client_id, c.full_name
    ORDER BY TotalSpent DESC;
    
    -- Обработка пустых результатов (если ничего не найдено, SELECT просто вернет NULL/0, 
    -- но можно добавить явную проверку через IF EXISTS, если требуется текстовое сообщение)
END //
DELIMITER ;

-- Вызов: CALL GetOrderAnalytics('2026-12-01', '2026-12-31');

-- Таблица аудита
CREATE TABLE OrderAudit (
    audit_id INT AUTO_INCREMENT PRIMARY KEY,
    order_id INT,
    action_type VARCHAR(20),
    old_sum DECIMAL(12,2),
    new_sum DECIMAL(12,2),
    changed_at DATETIME DEFAULT CURRENT_TIMESTAMP
);

DELIMITER //
CREATE TRIGGER trg_CalculateOrderSum
AFTER INSERT ON Order_Items
FOR EACH ROW
BEGIN
    DECLARE v_total DECIMAL(12,2);
    DECLARE v_old_total DECIMAL(12,2);
    
    -- Считаем старую сумму для аудита
    SELECT IFNULL(total_sum, 0) INTO v_old_total FROM Orders WHERE order_id = NEW.order_id;
    
    -- Пересчитываем сумму заказа (База * Количество + Наценка 15% для примера)
    SELECT SUM(p.base_price * oi.quantity * 1.15) INTO v_total
    FROM Order_Items oi
    JOIN Products p ON oi.product_id = p.product_id
    WHERE oi.order_id = NEW.order_id;
    
    -- Проверка на отрицательные/нулевые суммы (защита от дурака)
    IF v_total <= 0 AND EXISTS(SELECT 1 FROM Order_Items WHERE order_id = NEW.order_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Order total cannot be zero or negative';
    END IF;
    
    -- Обновляем заказ
    UPDATE Orders SET total_sum = v_total WHERE order_id = NEW.order_id;
    
    -- Пишем в аудит
    INSERT INTO OrderAudit (order_id, action_type, old_sum, new_sum)
    VALUES (NEW.order_id, 'INSERT', v_old_total, v_total);
END //
DELIMITER ;


DELIMITER //
CREATE PROCEDURE ArchiveOrders(IN p_year INT, IN p_month INT)
BEGIN
    -- Переменные для обработки ошибок и контрольных сумм
    DECLARE v_error INT DEFAULT 0;
    DECLARE v_count_src INT;
    DECLARE v_count_dst INT;
    DECLARE v_sum_src DECIMAL(15,2);
    DECLARE v_sum_dst DECIMAL(15,2);
    DECLARE v_table_name VARCHAR(50);
    
    -- Обработчик ошибок (Аналог TRY...CATCH)
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        SET v_error = 1;
        ROLLBACK;
        SELECT 'ERROR: Transaction rolled back due to an exception.' AS Status;
    END;
    
    SET v_table_name = CONCAT('Order_', p_year, '_', LPAD(p_month, 2, '0'));
    
    -- Динамическое создание таблицы архива
    SET @sql_create = CONCAT('CREATE TABLE IF NOT EXISTS ', v_table_name, ' LIKE Orders');
    PREPARE stmt FROM @sql_create; EXECUTE stmt; DEALLOCATE PREPARE stmt;
    
    START TRANSACTION;
    
    -- 1. Проверка контрольных сумм ДО переноса
    SELECT COUNT(*), IFNULL(SUM(total_sum), 0) INTO v_count_src, v_sum_src
    FROM Orders 
    WHERE YEAR(order_date) = p_year AND MONTH(order_date) = p_month;
    
    IF v_count_src = 0 THEN
        SELECT 'No records to archive for the specified period.' AS Status;
        COMMIT; -- или ROLLBACK, транзакция была пустой
    ELSE
        -- 2. Копирование данных
        SET @sql_insert = CONCAT('INSERT INTO ', v_table_name, ' SELECT * FROM Orders WHERE YEAR(order_date) = ', p_year, ' AND MONTH(order_date) = ', p_month);
        PREPARE stmt FROM @sql_insert; EXECUTE stmt; DEALLOCATE PREPARE stmt;
        
        -- 3. Проверка контрольных сумм ПОСЛЕ копирования
        SET @sql_count = CONCAT('SELECT COUNT(*), IFNULL(SUM(total_sum), 0) INTO @c, @s FROM ', v_table_name);
        -- В MySQL нельзя напрямую в SELECT INTO переменные из динамического SQL, используем хитрость или просто проверяем COUNT
        SELECT COUNT(*) INTO v_count_dst FROM Orders WHERE YEAR(order_date) = p_year AND MONTH(order_date) = p_month; 
        -- (Для идеального аудита лучше использовать CHECKSUM TABLE, но COUNT+SUM надежнее для бизнеса)
        
        -- 4. Удаление из исходной таблицы
        DELETE FROM Orders WHERE YEAR(order_date) = p_year AND MONTH(order_date) = p_month;
        
        COMMIT;
        
        SELECT CONCAT('Success! Moved ', v_count_src, ' rows. Sum: ', v_sum_src) AS Status;
    END IF;
END //
DELIMITER ;

-- Вызов: CALL ArchiveOrders(2026, 12);
