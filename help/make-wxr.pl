#!/usr/bin/perl
# 言語ごとのヘルプ本文（<言語>/evmemo-help2.html）から、次のものを作り直す。
#   evmemo-help2.wxr.xml  … WordPress のインポート用（言語ごとの固定ページ。スラッグは言語のコード、下書き）
#   <言語>/help-preview.html … 手元のブラウザーで確認する用（画像は img/ を参照）
#   <言語>/landing-preview.html … ランディングページ（<言語>/evmemo-landing.html）の確認用
# ページの URL は https://www.unagiworks.net/evmemo/help2/<言語>/ （親ページ help2 の子ページ）。
# ランディングページの URL は、日本語が https://www.unagiworks.net/evmemo/ 、英語が https://www.unagiworks.net/evmemo/en/ 。
# ランディングページは WXR に入れない（WordPress の固定ページに本文を貼り付ける）。
# 言語のコードは言語 DLL（EVMEMO.<言語>.DLL）と同じ。
# 使い方： help フォルダーで  perl make-wxr.pl
use strict; use warnings;

my $IMG_BASE = "https://www.unagiworks.net/wp-content/uploads/2026/11/";	# 本文中の画像 URL の先頭（メディアライブラリの場所）

# 言語のコード、ページのタイトル、プレビューのフォント
my @LANGS = (
	[ "ja", "EvMEMO ヘルプ",  '"Yu Gothic UI", "Meiryo", sans-serif' ],
	[ "en", "EvMEMO Help",    '"Segoe UI", sans-serif' ],
);

sub ReadFile { my ( $n ) = @_; local $/; open my $f, "<:raw", $n or die "$n: $!"; my $c = <$f>; close $f; $c }
sub WriteFile { my ( $n, $c ) = @_; open my $o, ">:raw", $n or die "$n: $!"; print $o $c; close $o }

my $items = "";
my $id = 0;
for my $l ( @LANGS ) {
	my ( $lang, $title, $font ) = @$l;
	my $c = ReadFile( "$lang/evmemo-help2.html" );
	die "$lang: 本文に ]]> が含まれています" if $c =~ /\]\]>/;
	$id ++;
	$items .= <<"EOT";
	<item>
		<title><![CDATA[$title]]></title>
		<dc:creator><![CDATA[admin]]></dc:creator>
		<description></description>
		<content:encoded><![CDATA[$c]]></content:encoded>
		<excerpt:encoded><![CDATA[]]></excerpt:encoded>
		<wp:post_id>$id</wp:post_id>
		<wp:comment_status><![CDATA[closed]]></wp:comment_status>
		<wp:ping_status><![CDATA[closed]]></wp:ping_status>
		<wp:post_name><![CDATA[$lang]]></wp:post_name>
		<wp:status><![CDATA[draft]]></wp:status>
		<wp:post_parent>0</wp:post_parent>
		<wp:menu_order>$id</wp:menu_order>
		<wp:post_type><![CDATA[page]]></wp:post_type>
		<wp:post_password><![CDATA[]]></wp:post_password>
		<wp:is_sticky>0</wp:is_sticky>
	</item>
EOT

	WritePreview( "$lang/help-preview.html", $lang, $title, $font, $c );
	WritePreview( "$lang/landing-preview.html", $lang, "EvMEMO", $font, ReadFile( "$lang/evmemo-landing.html" ) );
}

# 確認用のプレビュー（本文の画像 URL を img/ に置き換える）
sub WritePreview {
	my ( $file, $lang, $title, $font, $c ) = @_;
	( my $p = $c ) =~ s/\Q$IMG_BASE\E/..\/img\//g;
	WriteFile( $file, <<"EOT" );
<!doctype html>
<html lang="$lang">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>$title (preview)</title>
<style>
body { max-width: 760px; margin: 2em auto; padding: 0 16px; font-family: $font; line-height: 1.7; }
table { border-collapse: collapse; margin: 1em 0; }
th, td { border: 1px solid #bbb; padding: 4px 10px; text-align: left; vertical-align: top; }
th { background: #eee; }
kbd { border: 1px solid #999; border-radius: 3px; padding: 0 4px; font-family: inherit; font-size: 90%; background: #f6f6f6; }
figure { margin: 1em 0; } figure img { max-width: 100%; height: auto; border: 1px solid #ccc; } figcaption { font-size: 90%; color: #555; }
pre, code { font-family: Consolas, "MS Gothic", monospace; } pre { background: #f6f6f6; padding: 8px; }
</style>
</head>
<body>
<h1>$title</h1>
$p</body>
</html>
EOT
}

WriteFile( "evmemo-help2.wxr.xml", <<"EOT" );
<?xml version="1.0" encoding="UTF-8" ?>
<!-- EvMEMO 2.00 online help (WordPress pages, one per language). Import with Tools > Import > WordPress.
     After importing, set the parent of each page to "help2" so that the URL becomes /evmemo/help2/<lang>/. -->
<rss version="2.0"
	xmlns:excerpt="http://wordpress.org/export/1.2/excerpt/"
	xmlns:content="http://purl.org/rss/1.0/modules/content/"
	xmlns:wfw="http://wellformedweb.org/CommentAPI/"
	xmlns:dc="http://purl.org/dc/elements/1.1/"
	xmlns:wp="http://wordpress.org/export/1.2/"
>
<channel>
	<title>EvMEMO Help</title>
	<link>https://www.unagiworks.net</link>
	<description></description>
	<wp:wxr_version>1.2</wp:wxr_version>
	<wp:base_site_url>https://www.unagiworks.net</wp:base_site_url>
	<wp:base_blog_url>https://www.unagiworks.net</wp:base_blog_url>
$items</channel>
</rss>
EOT
print "ok\n";
