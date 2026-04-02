import { NextResponse } from 'next/server';
import { createClient } from '@/lib/supabase/server';
import { getWhiteLabelConfigByUserId } from '@/lib/white-label/config';

export const dynamic = 'force-dynamic';

export async function GET(request: Request) {
  try {
    const supabase = createClient() as any;
    const {
      data: { session },
    } = await supabase.auth.getSession();

    if (!session) {
      return NextResponse.json({ error: 'Unauthorized' }, { status: 401 });
    }

    const { searchParams } = new URL(request.url);
    const requestedUserId = searchParams.get('user_id');
    const userId = requestedUserId === session.user.id ? requestedUserId : session.user.id;
    const config = await getWhiteLabelConfigByUserId(userId);

    return NextResponse.json({ config });
  } catch (error) {
    console.error('White-label API error:', error);
    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}
