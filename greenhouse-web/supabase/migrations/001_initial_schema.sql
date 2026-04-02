CREATE EXTENSION IF NOT EXISTS "uuid-ossp";
CREATE EXTENSION IF NOT EXISTS "pgcrypto";

CREATE TABLE devices (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id UUID REFERENCES auth.users(id) NOT NULL,
  unique_code VARCHAR(8) UNIQUE NOT NULL,
  device_type VARCHAR(20) CHECK (device_type IN ('sensor', 'motor')),
  api_key_hash VARCHAR(255) NOT NULL,
  is_active BOOLEAN DEFAULT true,
  last_seen TIMESTAMPTZ,
  firmware_version VARCHAR(20),
  location JSONB,
  created_at TIMESTAMPTZ DEFAULT NOW(),
  updated_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE TABLE motors (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id UUID REFERENCES auth.users(id) NOT NULL,
  device_id UUID REFERENCES devices(id),
  unique_code VARCHAR(8) UNIQUE NOT NULL,
  open_time_seconds INTEGER DEFAULT 60 CHECK (open_time_seconds BETWEEN 1 AND 999),
  bed_number INTEGER DEFAULT 1,
  is_valve_open BOOLEAN DEFAULT false,
  last_action TIMESTAMPTZ,
  created_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE TABLE sensors (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id UUID REFERENCES auth.users(id) NOT NULL,
  device_id UUID REFERENCES devices(id),
  unique_code VARCHAR(8) UNIQUE NOT NULL,
  poll_interval_minutes INTEGER DEFAULT 240 CHECK (poll_interval_minutes BETWEEN 15 AND 1440),
  moisture_threshold INTEGER DEFAULT 30 CHECK (moisture_threshold BETWEEN 0 AND 100),
  motor_id UUID REFERENCES motors(id),
  bed_number INTEGER DEFAULT 1,
  last_moisture INTEGER,
  last_battery INTEGER,
  created_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE TABLE telemetry (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  sensor_id UUID REFERENCES sensors(id) ON DELETE CASCADE,
  moisture INTEGER NOT NULL CHECK (moisture BETWEEN 0 AND 100),
  battery INTEGER CHECK (battery BETWEEN 0 AND 100),
  packet_number INTEGER,
  received_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE TABLE events (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id UUID REFERENCES auth.users(id),
  sensor_id UUID REFERENCES sensors(id),
  motor_id UUID REFERENCES motors(id),
  event_type VARCHAR(50) NOT NULL,
  message TEXT,
  metadata JSONB,
  created_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE TABLE subscriptions (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  user_id UUID REFERENCES auth.users(id) UNIQUE NOT NULL,
  plan VARCHAR(20) CHECK (plan IN ('free', 'pro', 'business', 'enterprise')),
  devices_limit INTEGER DEFAULT 3,
  telemetry_retention_days INTEGER DEFAULT 7,
  stripe_customer_id VARCHAR(255),
  is_active BOOLEAN DEFAULT true,
  created_at TIMESTAMPTZ DEFAULT NOW(),
  updated_at TIMESTAMPTZ DEFAULT NOW()
);

CREATE INDEX idx_telemetry_sensor_id ON telemetry(sensor_id, received_at DESC);
CREATE INDEX idx_events_user_id ON events(user_id, created_at DESC);
CREATE INDEX idx_devices_user_id ON devices(user_id);
CREATE INDEX idx_sensors_user_id ON sensors(user_id);
CREATE INDEX idx_motors_user_id ON motors(user_id);

CREATE OR REPLACE FUNCTION update_updated_at_column()
RETURNS TRIGGER AS $$
BEGIN
  NEW.updated_at = NOW();
  RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER update_devices_updated_at
  BEFORE UPDATE ON devices
  FOR EACH ROW
  EXECUTE FUNCTION update_updated_at_column();

CREATE TRIGGER update_subscriptions_updated_at
  BEFORE UPDATE ON subscriptions
  FOR EACH ROW
  EXECUTE FUNCTION update_updated_at_column();
