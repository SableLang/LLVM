/* What LLVM's archives call that is left out. The backends lld's linkers name
   and Sable does not ship are out/backends.c, which link.sh writes. */

/* libxml2: only merging Windows manifests calls it, which Sable never asks for. */
#define X(n) void *n(void) { return 0; }
X(xmlAddChild) X(xmlCopyNamespace) X(xmlDocDumpFormatMemoryEnc) X(xmlDocGetRootElement) X(xmlDocSetRootElement)
X(xmlFreeDoc) X(xmlFreeNode) X(xmlFreeNs) X(xmlNewDoc) X(xmlNewNs) X(xmlNewProp) X(xmlReadMemory)
X(xmlSetGenericErrorFunc) X(xmlStrdup) X(xmlUnlinkNode)
static void nofree(void *p) { (void)p; }
void (*xmlFree)(void *) = nofree;
