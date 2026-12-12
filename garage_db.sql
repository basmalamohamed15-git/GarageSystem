-- =====================================================
--  Garage Management System - Database (MySQL / MariaDB - XAMPP)
--  Tables: employees, parking_spots (20), cars, invoices
-- =====================================================

DROP DATABASE IF EXISTS garage_db;
CREATE DATABASE garage_db CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE garage_db;

-- ---------- 1) Employees (login) ----------
CREATE TABLE employees (
  employee_id   INT AUTO_INCREMENT PRIMARY KEY,
  full_name     VARCHAR(100) NOT NULL,
  username      VARCHAR(50)  NOT NULL UNIQUE,
  password_hash CHAR(64)     NOT NULL,            -- SHA2(password, 256)
  role          ENUM('admin','cashier') NOT NULL DEFAULT 'cashier',
  phone         VARCHAR(20),
  is_active     TINYINT(1) NOT NULL DEFAULT 1,
  created_at    DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB;

-- ---------- 2) Parking spots (20) ----------
CREATE TABLE parking_spots (
  spot_id     INT AUTO_INCREMENT PRIMARY KEY,
  spot_code   VARCHAR(5) NOT NULL UNIQUE,         -- A1 .. B10
  row_label   CHAR(1)    NOT NULL,                -- row on the map
  position_no TINYINT    NOT NULL                 -- column on the map
) ENGINE=InnoDB;

-- ---------- 3) Cars ----------
CREATE TABLE cars (
  car_id       INT AUTO_INCREMENT PRIMARY KEY,
  plate_number VARCHAR(20)  NOT NULL UNIQUE,
  car_type     VARCHAR(50)  NOT NULL,
  owner_name   VARCHAR(100) NOT NULL,
  owner_phone  VARCHAR(20)  NOT NULL,
  created_at   DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  KEY idx_owner (owner_name)
) ENGINE=InnoDB;

-- ---------- 4) Invoices (one row per visit) ----------
CREATE TABLE invoices (
  invoice_id  INT AUTO_INCREMENT PRIMARY KEY,
  car_id      INT NOT NULL,
  spot_id     INT NOT NULL,
  employee_id INT NOT NULL,
  entry_time  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  exit_time   DATETIME NULL,                      -- NULL = car still inside
  hourly_rate DECIMAL(8,2)  NOT NULL DEFAULT 10.00,
  total_cost  DECIMAL(10,2) NULL,
  -- Error prevention: these are filled only while the car is inside,
  -- so the same car / the same spot can't have two open visits.
  active_car  INT AS (IF(exit_time IS NULL, car_id,  NULL)) STORED,
  active_spot INT AS (IF(exit_time IS NULL, spot_id, NULL)) STORED,
  UNIQUE KEY uq_active_car  (active_car),
  UNIQUE KEY uq_active_spot (active_spot),
  KEY idx_exit_time  (exit_time),
  KEY idx_entry_time (entry_time),
  CONSTRAINT fk_inv_car  FOREIGN KEY (car_id)      REFERENCES cars(car_id),
  CONSTRAINT fk_inv_spot FOREIGN KEY (spot_id)     REFERENCES parking_spots(spot_id),
  CONSTRAINT fk_inv_emp  FOREIGN KEY (employee_id) REFERENCES employees(employee_id)
) ENGINE=InnoDB;

-- ---------- View: live map of spots ----------
CREATE VIEW v_spot_status AS
SELECT s.spot_id, s.spot_code, s.row_label, s.position_no,
       IF(i.invoice_id IS NULL, 'free', 'occupied') AS status,
       c.plate_number, c.owner_name, i.entry_time
FROM parking_spots s
LEFT JOIN invoices i ON i.spot_id = s.spot_id AND i.exit_time IS NULL
LEFT JOIN cars c     ON c.car_id  = i.car_id;

-- ---------- Procedures: entry & exit ----------
DELIMITER $$

-- p_spot = NULL -> first free spot is chosen automatically
CREATE PROCEDURE sp_car_entry(
  IN p_plate VARCHAR(20), IN p_type VARCHAR(50), IN p_owner VARCHAR(100),
  IN p_phone VARCHAR(20), IN p_employee INT, IN p_spot INT)
BEGIN
  DECLARE v_car INT DEFAULT NULL;
  DECLARE v_spot INT DEFAULT NULL;
  DECLARE v_inv INT DEFAULT NULL;

  SET v_car = (SELECT car_id FROM cars WHERE plate_number = p_plate);

  IF v_car IS NOT NULL AND EXISTS
     (SELECT 1 FROM invoices WHERE car_id = v_car AND exit_time IS NULL) THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'CAR_ALREADY_INSIDE';
  END IF;

  IF p_spot IS NULL THEN
    SET v_spot = (SELECT spot_id FROM v_spot_status
                  WHERE status = 'free' ORDER BY spot_id LIMIT 1);
    IF v_spot IS NULL THEN
      SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'GARAGE_FULL';
    END IF;
  ELSE
    IF NOT EXISTS (SELECT 1 FROM parking_spots WHERE spot_id = p_spot) THEN
      SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'SPOT_NOT_FOUND';
    END IF;
    IF EXISTS (SELECT 1 FROM invoices WHERE spot_id = p_spot AND exit_time IS NULL) THEN
      SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'SPOT_OCCUPIED';
    END IF;
    SET v_spot = p_spot;
  END IF;

  IF v_car IS NULL THEN
    INSERT INTO cars (plate_number, car_type, owner_name, owner_phone)
    VALUES (p_plate, p_type, p_owner, p_phone);
    SET v_car = LAST_INSERT_ID();
  ELSE
    UPDATE cars SET car_type = p_type, owner_name = p_owner, owner_phone = p_phone
    WHERE car_id = v_car;
  END IF;

  INSERT INTO invoices (car_id, spot_id, employee_id) VALUES (v_car, v_spot, p_employee);
  SET v_inv = LAST_INSERT_ID();

  SELECT i.invoice_id, s.spot_code, i.entry_time
  FROM invoices i JOIN parking_spots s ON s.spot_id = i.spot_id
  WHERE i.invoice_id = v_inv;
END$$

-- Cost = hourly_rate x hours (rounded up, minimum 1 hour)
CREATE PROCEDURE sp_car_exit(IN p_plate VARCHAR(20))
BEGIN
  DECLARE v_inv INT DEFAULT NULL;

  SET v_inv = (SELECT i.invoice_id FROM invoices i
               JOIN cars c ON c.car_id = i.car_id
               WHERE c.plate_number = p_plate AND i.exit_time IS NULL);

  IF v_inv IS NULL THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'CAR_NOT_INSIDE';
  END IF;

  UPDATE invoices
  SET exit_time  = NOW(),
      total_cost = GREATEST(1, CEIL(TIMESTAMPDIFF(MINUTE, entry_time, NOW()) / 60)) * hourly_rate
  WHERE invoice_id = v_inv;

  SELECT i.invoice_id, c.plate_number, c.owner_name, s.spot_code,
         i.entry_time, i.exit_time, i.hourly_rate, i.total_cost
  FROM invoices i
  JOIN cars c          ON c.car_id  = i.car_id
  JOIN parking_spots s ON s.spot_id = i.spot_id
  WHERE i.invoice_id = v_inv;
END$$

DELIMITER ;

-- =====================================================
--  Sample data
-- =====================================================

-- Logins:  admin / admin123   |   cashier1 / 1234   |   cashier2 / 1234
INSERT INTO employees (full_name, username, password_hash, role, phone) VALUES
('أحمد محمود', 'admin',    SHA2('admin123', 256), 'admin',   '01001234567'),
('منى علي',    'cashier1', SHA2('1234', 256),     'cashier', '01112345678'),
('كريم حسن',   'cashier2', SHA2('1234', 256),     'cashier', '01223456789');

INSERT INTO parking_spots (spot_code, row_label, position_no) VALUES
('A1','A',1),('A2','A',2),('A3','A',3),('A4','A',4),('A5','A',5),
('A6','A',6),('A7','A',7),('A8','A',8),('A9','A',9),('A10','A',10),
('B1','B',1),('B2','B',2),('B3','B',3),('B4','B',4),('B5','B',5),
('B6','B',6),('B7','B',7),('B8','B',8),('B9','B',9),('B10','B',10);

INSERT INTO cars (plate_number, car_type, owner_name, owner_phone) VALUES
('س ص ع 1234', 'تويوتا كورولا',     'محمد إبراهيم', '01011112222'),
('ق ر س 4521', 'هيونداي إلنترا',    'سارة أحمد',    '01122223333'),
('ن ط ب 7788', 'كيا سيراتو',        'عمر خالد',     '01233334444'),
('م ل ك 3090', 'نيسان صني',         'ياسمين محمد',  '01544445555'),
('ج د هـ 6612', 'شيفروليه أوبترا',  'محمود سامي',   '01055556666'),
('ف و ي 2468', 'ميتسوبيشي لانسر',   'نور الدين',    '01166667777'),
('ر ع أ 1357', 'سكودا أوكتافيا',    'هالة مصطفى',   '01277778888'),
('ب ت ث 9900', 'بي إم دبليو 320',   'طارق فؤاد',    '01588889999');

-- Finished visits (yesterday + today) and cars still inside now
INSERT INTO invoices (car_id, spot_id, employee_id, entry_time, exit_time) VALUES
(1, 3, 2, NOW() - INTERVAL 1 DAY - INTERVAL 6 HOUR, NOW() - INTERVAL 1 DAY - INTERVAL 3 HOUR),
(2, 4, 2, NOW() - INTERVAL 1 DAY - INTERVAL 5 HOUR, NOW() - INTERVAL 1 DAY - INTERVAL 4 HOUR),
(3, 6, 3, NOW() - INTERVAL 5 HOUR,                 NOW() - INTERVAL 2 HOUR),
(4, 7, 2, NOW() - INTERVAL 4 HOUR,                 NOW() - INTERVAL 150 MINUTE),
(5, 8, 3, NOW() - INTERVAL 3 HOUR,                 NOW() - INTERVAL 1 HOUR),
-- still inside (exit_time = NULL)
(6, 1, 2, NOW() - INTERVAL 2 HOUR,   NULL),
(7, 2, 3, NOW() - INTERVAL 45 MINUTE, NULL),
(8, 5, 2, NOW() - INTERVAL 20 MINUTE, NULL);

UPDATE invoices
SET total_cost = GREATEST(1, CEIL(TIMESTAMPDIFF(MINUTE, entry_time, exit_time) / 60)) * hourly_rate
WHERE exit_time IS NOT NULL;
