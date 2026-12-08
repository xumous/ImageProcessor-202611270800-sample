package ml

let html = """
<!doctype html>
<html><body>
<div id="a">hello</div>
<script>var x = "a" + 1;</script>
</body></html>
"""

main() {
    println(html.size)
    println(html)
}
