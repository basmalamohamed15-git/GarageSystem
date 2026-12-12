-- =====================================================
--  Ready queries for the Qt program (garage_db)
--  :name = value bound from C++ with QSqlQuery::bindValue(":name", ...)
-- =====================================================
USE garage_db;

-- 1) Login
SELECT employee_id, full_name, role
FROM employees
WHERE username = :username
  AND password_hash = SHA2(:password, 256)
  AND is_active = 1;

-- 2) Car entry (spot = NULL for automatic spot)
--    Errors: CAR_ALREADY_INSIDE, GARAGE_FULL, SPOT_OCCUPIED, SPOT_NOT_FOUND
CALL sp_car_entry(:plate, :car_type, :owner, :phone, :employee_id, :spot_id);

-- 3) Car exit + cost      Error: CAR_NOT_INSIDE
CALL sp_car_exit(:plate);

-- 4) Search by plate number (partial match) - car data + all its visits
SELECT c.plate_number, c.car_type, c.owner_name, c.owner_phone,
       s.spot_code, i.entry_time, i.exit_time, i.total_cost,
       IF(i.exit_time IS NULL, 'inside', 'left') AS state
FROM cars c
LEFT JOIN invoices i      ON i.car_id  = c.car_id
LEFT JOIN parking_spots s ON s.spot_id = i.spot_id
WHERE c.plate_number LIKE CONCAT('%', :plate, '%')
ORDER BY i.entry_time DESC;

-- 5) Search by owner name (partial match)
SELECT c.plate_number, c.car_type, c.owner_name, c.owner_phone,
       s.spot_code, i.entry_time, i.exit_time, i.total_cost,
       IF(i.exit_time IS NULL, 'inside', 'left') AS state
FROM cars c
LEFT JOIN invoices i      ON i.car_id  = c.car_id
LEFT JOIN parking_spots s ON s.spot_id = i.spot_id
WHERE c.owner_name LIKE CONCAT('%', :owner, '%')
ORDER BY i.entry_time DESC;

-- 6) Live map (20 spots with colors: free / occupied)
SELECT * FROM v_spot_status ORDER BY row_label, position_no;

-- 7) Free / occupied count (for the "garage full" warning)
SELECT SUM(status = 'free') AS free_spots,
       SUM(status = 'occupied') AS occupied_spots
FROM v_spot_status;

-- 8) Today's revenue
SELECT COUNT(*) AS cars_left_today,
       COALESCE(SUM(total_cost), 0) AS revenue_today
FROM invoices
WHERE exit_time >= CURDATE() AND exit_time < CURDATE() + INTERVAL 1 DAY;

-- 9) Daily report for Excel (any day: pass the date as 'YYYY-MM-DD')
SELECT i.invoice_id, c.plate_number, c.car_type, c.owner_name,
       s.spot_code, e.full_name AS cashier,
       i.entry_time, i.exit_time, i.total_cost
FROM invoices i
JOIN cars c          ON c.car_id      = i.car_id
JOIN parking_spots s ON s.spot_id     = i.spot_id
JOIN employees e     ON e.employee_id = i.employee_id
WHERE DATE(i.entry_time) = :report_date OR DATE(i.exit_time) = :report_date
ORDER BY i.entry_time;
