-- 1. Создание администратора sa (если еще не создан)
CREATE USER IF NOT EXISTS 'sa'@'localhost' IDENTIFIED BY 'De_05';
GRANT ALL PRIVILEGES ON *.* TO 'sa'@'localhost' WITH GRANT OPTION;
FLUSH PRIVILEGES;

-- 2. Создание базы данных BD и таблицы Users
CREATE DATABASE IF NOT EXISTS BD;
USE BD;

CREATE TABLE IF NOT EXISTS Users (
    id INT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) NOT NULL,
    password VARCHAR(50) NOT NULL
);

-- 3. Функция для генерации случайной строки из 5 символов (буквы + цифры)
DELIMITER //
CREATE FUNCTION IF NOT EXISTS RandomString() RETURNS VARCHAR(5)
DETERMINISTIC
BEGIN
    DECLARE chars VARCHAR(62) DEFAULT 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';
    DECLARE result VARCHAR(5) DEFAULT '';
    DECLARE i INT DEFAULT 1;
    WHILE i <= 5 DO
        SET result = CONCAT(result, SUBSTRING(chars, FLOOR(1 + RAND() * 62), 1));
        SET i = i + 1;
    END WHILE;
    RETURN result;
END //
DELIMITER ;

-- 4. Процедура для создания 10 пользователей и баз данных
DELIMITER //
CREATE PROCEDURE IF NOT EXISTS SetupUsersAndDBs()
BEGIN
    DECLARE i INT DEFAULT 1;
    DECLARE pwd VARCHAR(5);
    DECLARE db_name VARCHAR(10);
    DECLARE user_name VARCHAR(10);

    WHILE i <= 10 DO
        SET pwd = RandomString();
        SET db_name = CONCAT('BD', i);
        SET user_name = CONCAT('user', i);

        -- Создание БД
        SET @sql = CONCAT('CREATE DATABASE IF NOT EXISTS ', db_name);
        PREPARE stmt FROM @sql; EXECUTE stmt; DEALLOCATE PREPARE stmt;

        -- Создание пользователя
        SET @sql = CONCAT('CREATE USER IF NOT EXISTS ''', user_name, '''@''localhost'' IDENTIFIED BY ''', pwd, '''');
        PREPARE stmt FROM @sql; EXECUTE stmt; DEALLOCATE PREPARE stmt;

        -- Выдача прав только на свою БД
        SET @sql = CONCAT('GRANT ALL PRIVILEGES ON ', db_name, '.* TO ''', user_name, '''@''localhost''');
        PREPARE stmt FROM @sql; EXECUTE stmt; DEALLOCATE PREPARE stmt;

        -- Запись в таблицу Users
        INSERT INTO BD.Users (username, password) VALUES (user_name, pwd);

        SET i = i + 1;
    END WHILE;
END //
DELIMITER ;

-- Запуск процедуры
CALL SetupUsersAndDBs();

-- Очистка временных объектов
DROP PROCEDURE IF EXISTS SetupUsersAndDBs;
DROP FUNCTION IF EXISTS RandomString;

USE BD;

-- 1. Шифрование всех паролей в таблице Users
ALTER TABLE Users MODIFY password VARBINARY(255); -- Изменяем тип для хранения бинарных данных

UPDATE Users 
SET password = AES_ENCRYPT(password, 'SecretKey2026');

-- 2. Скрипт для отображения данных с расшифрованными паролями
SELECT 
    id,
    username,
    CAST(AES_DECRYPT(password, 'SecretKey2026') AS CHAR) AS decrypted_password
FROM Users;

mysqldump -u sa -pDe_05 BD > BD_backup.sql
mysql -u sa -pDe_05 BD < BD_backup.sql

CREATE DATABASE IF NOT EXISTS FurnitureFactory;
USE FurnitureFactory;

-- 1. Заказчики (из JSON)
CREATE TABLE Customers (
    id VARCHAR(20) PRIMARY KEY,
    name VARCHAR(255) NOT NULL,
    inn VARCHAR(20) UNIQUE,
    address VARCHAR(255),
    phone VARCHAR(20),
    is_salesman BOOLEAN DEFAULT FALSE,
    is_buyer BOOLEAN DEFAULT FALSE
);

-- 2. Материалы
CREATE TABLE Materials (
    id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(255) NOT NULL,
    unit VARCHAR(20) NOT NULL,
    price DECIMAL(10, 2) NOT NULL
);

-- 3. Продукция
CREATE TABLE Products (
    id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(255) NOT NULL,
    selling_price DECIMAL(10, 2) NOT NULL
);

-- 4. Спецификация (Связь многие-ко-многим с доп. атрибутом)
CREATE TABLE Product_Materials (
    product_id INT,
    material_id INT,
    quantity DECIMAL(10, 3) NOT NULL,
    PRIMARY KEY (product_id, material_id),
    FOREIGN KEY (product_id) REFERENCES Products(id) ON DELETE CASCADE,
    FOREIGN KEY (material_id) REFERENCES Materials(id) ON DELETE CASCADE
);

-- 5. Заказы покупателей
CREATE TABLE Orders (
    id INT AUTO_INCREMENT PRIMARY KEY,
    customer_id VARCHAR(20) NOT NULL,
    order_date DATE NOT NULL,
    total_amount DECIMAL(15, 2) DEFAULT 0.00,
    FOREIGN KEY (customer_id) REFERENCES Customers(id) ON DELETE RESTRICT
);

-- 6. Состав заказа
CREATE TABLE Order_Items (
    id INT AUTO_INCREMENT PRIMARY KEY,
    order_id INT NOT NULL,
    product_id INT NOT NULL,
    quantity INT NOT NULL,
    FOREIGN KEY (order_id) REFERENCES Orders(id) ON DELETE CASCADE,
    FOREIGN KEY (product_id) REFERENCES Products(id) ON DELETE RESTRICT
);

-- === НАЧАЛЬНЫЕ ДАННЫЕ (минимум 3 записи) ===
INSERT INTO Customers (id, name, inn, address, phone, is_salesman, is_buyer) VALUES
('000000001', 'ООО "Офис-Стиль"', '7701234567', 'г. Москва, ул. Ленина, 15', '+79184572398', FALSE, TRUE),
('000000003', 'ООО "Гостиный двор"', '4140784214', 'г. Омск, ул. Строителей, 294', '+79882584546', FALSE, TRUE),
('000000005', 'ООО "Школа №15"', '2629011278', 'г. Калуга, ул. Пушкина, 94', '+79184572398', FALSE, TRUE);

INSERT INTO Materials (id, name, unit, price) VALUES
(1, 'ЛДСП 16 мм белый', 'м^2', 950.00),
(2, 'Кромка ПВХ 2 мм', 'м', 40.00),
(3, 'Фурнитура мебельная', 'компл', 1250.00);

INSERT INTO Products (id, name, selling_price) VALUES
(1, 'Стол письменный «Практик»', 3200.00),
(2, 'Шкаф для документов «Стандарт»', 5400.00),
(3, 'Тумба под принтер', 1500.00);

INSERT INTO Product_Materials (product_id, material_id, quantity) VALUES
(1, 1, 1.200), -- Стол: 1.2 м2 ЛДСП
(1, 2, 4.500), -- Стол: 4.5 м Кромки
(2, 1, 2.500), -- Шкаф: 2.5 м2 ЛДСП
(2, 3, 1.000); -- Шкаф: 1 компл фурнитуры

INSERT INTO Orders (id, customer_id, order_date, total_amount) VALUES
(1, '000000001', '2025-06-06', 0.00),
(2, '000000003', '2025-06-15', 0.00),
(3, '000000005', '2025-07-01', 0.00);

INSERT INTO Order_Items (order_id, product_id, quantity) VALUES
(1, 1, 12),
(1, 2, 9),
(2, 3, 10);

DELIMITER //
CREATE PROCEDURE GetOrderStats(IN start_date DATE, IN end_date DATE)
BEGIN
    SELECT 
        c.name AS 'Заказчик',
        COUNT(o.id) AS 'Всего заказов',
        SUM(oi.quantity) AS 'Общее кол-во продукции',
        SUM(o.total_amount) AS 'Общая сумма'
    FROM Orders o
    JOIN Customers c ON o.customer_id = c.id
    LEFT JOIN Order_Items oi ON o.id = oi.order_id
    WHERE o.order_date BETWEEN start_date AND end_date
    GROUP BY c.id, c.name;
END //
DELIMITER ;

-- Проверка: CALL GetOrderStats('2025-06-01', '2025-06-30');


DELIMITER //

-- Вспомогательная процедура для пересчета суммы конкретного заказа
CREATE PROCEDURE RecalculateOrderTotal(IN p_order_id INT)
BEGIN
    DECLARE v_total DECIMAL(15, 2);
    
    -- Сумма = Кол-во в заказе * (Сумма(Кол-во материала * Цена материала) для этого продукта)
    SELECT SUM(oi.quantity * (
        SELECT COALESCE(SUM(pm.quantity * m.price), 0)
        FROM Product_Materials pm
        JOIN Materials m ON pm.material_id = m.id
        WHERE pm.product_id = oi.product_id
    )) INTO v_total
    FROM Order_Items oi
    WHERE oi.order_id = p_order_id;

    UPDATE Orders 
    SET total_amount = COALESCE(v_total, 0) 
    WHERE id = p_order_id;
END //

-- Триггеры для INSERT, UPDATE, DELETE
CREATE TRIGGER trg_order_ins AFTER INSERT ON Order_Items
FOR EACH ROW CALL RecalculateOrderTotal(NEW.order_id);

CREATE TRIGGER trg_order_upd AFTER UPDATE ON Order_Items
FOR EACH ROW CALL RecalculateOrderTotal(NEW.order_id);

CREATE TRIGGER trg_order_del AFTER DELETE ON Order_Items
FOR EACH ROW CALL RecalculateOrderTotal(OLD.order_id);

DELIMITER ;


USE FurnitureFactory;

-- 1. Создание архивной таблицы (структура как у Orders)
CREATE TABLE IF NOT EXISTS Order_june LIKE Orders;

-- 2. Копирование данных за июнь
INSERT INTO Order_june
SELECT * FROM Orders WHERE MONTH(order_date) = 6;

-- 3. Удаление перенесенных строк из основной таблицы
DELETE FROM Orders WHERE MONTH(order_date) = 6;
