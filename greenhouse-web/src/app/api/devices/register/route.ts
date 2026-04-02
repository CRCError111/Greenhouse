import { NextRequest, NextResponse } from 'next/server';
import { createAdminClient } from '@/lib/supabase/server';
import crypto from 'crypto';

export const dynamic = 'force-dynamic';

export async function POST(request: NextRequest) {
  try {
    const body = await request.json();
    const { token, unique_code, device_type, firmware_version } = body;

    // Валидация
    if (!token || !unique_code || !device_type) {
      return NextResponse.json(
        { error: 'Missing required fields' },
        { status: 400 }
      );
    }

    const supabase = createAdminClient() as any;

    // Проверка токена регистрации
    const { data: tokenData, error: tokenError } = await supabase
      .from('device_registration_tokens')
      .select('id, user_id, device_type, expires_at, used')
      .eq('token', token)
      .single();

    if (tokenError || !tokenData) {
      return NextResponse.json(
        { error: 'Invalid token' },
        { status: 400 }
      );
    }

    if (tokenData.used) {
      return NextResponse.json(
        { error: 'Token already used' },
        { status: 400 }
      );
    }

    if (new Date(tokenData.expires_at) < new Date()) {
      return NextResponse.json(
        { error: 'Token expired' },
        { status: 400 }
      );
    }

    if (tokenData.device_type !== device_type) {
      return NextResponse.json(
        { error: 'Device type mismatch' },
        { status: 400 }
      );
    }

    // Генерация API ключа
    const apiKey = `sk_live_${crypto.randomBytes(24).toString('hex')}`;
    const apiKeyHash = crypto
      .createHash('sha256')
      .update(apiKey)
      .digest('hex');

    // Создание устройства
    const { data: device, error: deviceError } = await supabase
      .from('devices')
      .insert({
        user_id: tokenData.user_id,
        unique_code,
        device_type,
        api_key_hash: apiKeyHash,
        firmware_version,
        is_active: true,
      })
      .select()
      .single();

    if (deviceError) {
      throw deviceError;
    }

    // Помечаем токен как использованный
    await supabase
      .from('device_registration_tokens')
      .update({ used: true })
      .eq('id', tokenData.id);

    // Создаём запись в sensors/motors
    if (device_type === 'sensor') {
      await supabase.from('sensors').insert({
        user_id: tokenData.user_id,
        device_id: device.id,
        unique_code,
        bed_number: 1,
        moisture_threshold: 30,
        poll_interval_minutes: 240,
      });
    } else {
      await supabase.from('motors').insert({
        user_id: tokenData.user_id,
        device_id: device.id,
        unique_code,
        bed_number: 1,
        open_time_seconds: 60,
      });
    }

    return NextResponse.json({
      status: 'ok',
      api_key: apiKey,
      device_id: device.id,
      unique_code,
    });
  } catch (error) {
    console.error('Device registration error:', error);
    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}
