-- Koi 数据库结构。用 MySQL 管理员执行：sudo mysql < sql/schema.sql
-- 可重复执行：库和表已存在时不做任何改动。

CREATE DATABASE IF NOT EXISTS koi CHARACTER SET utf8mb4;
USE koi;

-- 用户表：一行一个账号
CREATE TABLE IF NOT EXISTS users (
    -- 用户编号，后续目录、文件都按它归属
    id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    -- 用户名，只含字母、数字、下划线；ascii_bin 表示区分大小写
    username VARCHAR(32) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
    -- argon2id 的 PHC 字符串（含参数、盐、哈希），从不存明文密码
    password_hash VARCHAR(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
    -- 注册时间，插入时由数据库填写
    created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    -- 用户名唯一：注册时靠它判断重名
    UNIQUE KEY uk_users_username (username)
) ENGINE = InnoDB;
