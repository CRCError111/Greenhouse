import { createServerClient, type CookieOptions } from '@supabase/ssr';
import { NextResponse, type NextRequest } from 'next/server';
import { getWhiteLabelConfig } from './src/lib/white-label/config';

export async function middleware(request: NextRequest) {
  let response = NextResponse.next({
    request: {
      headers: request.headers,
    },
  });

  // Supabase Auth
  const supabase = createServerClient(
    process.env.NEXT_PUBLIC_SUPABASE_URL!,
    process.env.NEXT_PUBLIC_SUPABASE_ANON_KEY!,
    {
      cookies: {
        get(name: string) {
          return request.cookies.get(name)?.value;
        },
        set(name: string, value: string, options: CookieOptions) {
          response.cookies.set({ name, value, ...options });
        },
        remove(name: string, options: CookieOptions) {
          response.cookies.set({ name, value: '', ...options });
        },
      },
    }
  );

  // Обновление сессии
  await supabase.auth.getSession();

  // White-label конфигурация на основе домена
  const host = request.headers.get('host') || '';
  const whiteLabelConfig = await getWhiteLabelConfig(host);
  
  if (whiteLabelConfig) {
    response.headers.set('x-white-label-config', JSON.stringify(whiteLabelConfig));
  }

  // Защита маршрутов дашборда
  const { pathname } = request.nextUrl;
  const protectedPaths = ['/dashboard', '/sensors', '/motors', '/settings', '/billing'];
  
  if (protectedPaths.some(path => pathname.startsWith(path))) {
    const { data: { session } } = await supabase.auth.getSession();
    
    if (!session) {
      const loginUrl = new URL('/login', request.url);
      loginUrl.searchParams.set('redirect', pathname);
      return NextResponse.redirect(loginUrl);
    }
  }

  return response;
}

export const config = {
  matcher: ['/((?!_next/static|_next/image|favicon.ico).*)'],
};